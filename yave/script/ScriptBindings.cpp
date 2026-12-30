/*******************************
Copyright (c) 2016-2026 Grégoire Angerand

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
**********************************/

#include "ScriptBindings.h"

#include <yave/ecs/EntityWorld.h>

#include <y/utils/format.h>
#include <y/utils/log.h>

#include <lua.h>
#include <lualib.h>

#include <algorithm>

namespace yave {

enum ScriptUserdataTag : int {
    EntityTag = 1,
    ComponentTag,
    ComponentTypeTag,
    QuaternionTag,
};

struct ScriptComponentHandle {
    ecs::EntityId entity;
    u32 type = 0;
};

struct ScriptComponentRef {
    const ScriptBindings::ComponentType& type;
    ScriptContext context;
};


template<typename T>
static void push_script_userdata(lua_State* state, int tag, const T& value) {
    static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>);
    ::new(lua_newuserdatataggedwithmetatable(state, sizeof(T), tag)) T(value);
}

template<typename T>
static const T& check_script_userdata(lua_State* state, int index, int tag, std::string_view name) {
    if(const void* data = lua_touserdatatagged(state, index, tag)) {
        return *static_cast<const T*>(data);
    }
    throw ScriptBindingError(fmt("expected {}, got {}", name, std::string_view(luaL_typename(state, index))));
}

static ecs::EntityId check_script_entity(lua_State* state, int index) {
    return check_script_userdata<ecs::EntityId>(state, index, EntityTag, "Entity");
}

static const ScriptComponentHandle& check_script_component(lua_State* state, int index) {
    return check_script_userdata<ScriptComponentHandle>(state, index, ComponentTag, "component");
}

static const math::Quaternion<>& check_script_quaternion(lua_State* state, int index) {
    return check_script_userdata<math::Quaternion<>>(state, index, QuaternionTag, "Quaternion");
}

static std::string_view check_script_name(lua_State* state, int index) {
    if(lua_type(state, index) != LUA_TSTRING) {
        throw ScriptBindingError(fmt("expected a name, got {}", std::string_view(luaL_typename(state, index))));
    }
    usize len = 0;
    const char* str = lua_tolstring(state, index, &len);
    return std::string_view(str, len);
}

static ScriptValue to_script_value(lua_State* state, int index) {
    switch(lua_type(state, index)) {
        case LUA_TNONE:
        case LUA_TNIL:
            return {};

        case LUA_TBOOLEAN:
            return lua_toboolean(state, index) != 0;

        case LUA_TNUMBER:
            return lua_tonumber(state, index);

        case LUA_TSTRING:
            return check_script_name(state, index);

        case LUA_TVECTOR: {
            const float* vec = lua_tovector(state, index);
            return math::Vec3(vec[0], vec[1], vec[2]);
        }

        case LUA_TUSERDATA:
            if(lua_userdatatag(state, index) == EntityTag) {
                return check_script_entity(state, index);
            }
            if(lua_userdatatag(state, index) == QuaternionTag) {
                return check_script_quaternion(state, index);
            }
        break;

        default:
        break;
    }

    throw ScriptBindingError(fmt("unsupported value of type {}", std::string_view(luaL_typename(state, index))));
}

static const ScriptBindings& script_bindings(lua_State* state) {
    return *static_cast<const ScriptBindings*>(lua_tolightuserdata(state, lua_upvalueindex(1)));
}

template<int (*F)(lua_State*)>
static int script_function(lua_State* state) {
    core::String error;
    try {
        return F(state);
    } catch(const std::runtime_error& e) {
        error = std::string_view(e.what());
    }
    luaL_error(state, "%s", error.data());
}

template<typename F>
static auto with_script_error_prefix(std::string_view type, std::string_view member, F&& func) {
    try {
        return func();
    } catch(const std::runtime_error& e) {
        throw ScriptBindingError(fmt_to_owned("{}.{}: {}", type, member, e.what()));
    }
}


static ScriptComponentRef check_script_component_ref(lua_State* state) {
    const ScriptBindings& bindings = script_bindings(state);
    const ScriptComponentHandle handle = check_script_component(state, 1);
    return {bindings.component_type(handle.type), {bindings.world(), handle.entity}};
}

static const ScriptComponentApi::Property& find_writable_property(const ScriptBindings::ComponentType& type, std::string_view name) {
    const ScriptComponentApi::Property* property = type.api.find_property(name);
    if(!property) {
        throw ScriptBindingError(fmt("{} has no property \"{}\"", type.name, name));
    }
    if(!property->set) {
        throw ScriptBindingError(fmt("{}.{} is read-only", type.name, name));
    }
    return *property;
}

static void add_script_component(lua_State* state, ecs::EntityWorld& world, ecs::EntityId id, const ScriptBindings::ComponentType& type) {
    core::Vector<std::pair<const ScriptComponentApi::Property*, ScriptValue>> values;

    if(!lua_isnoneornil(state, 3)) {
        if(!lua_istable(state, 3)) {
            throw ScriptBindingError(fmt("expected a table of properties, got {}", std::string_view(luaL_typename(state, 3))));
        }

        lua_pushnil(state);
        while(lua_next(state, 3)) {
            const std::string_view name = check_script_name(state, -2);
            const ScriptComponentApi::Property& property = find_writable_property(type, name);
            values.emplace_back(&property, with_script_error_prefix(type.name, name, [&] { return to_script_value(state, -1); }));
            lua_pop(state, 1);
        }
    }

    if(!world.has_component(id, type.info.type_id) || world.is_removal_pending(id, type.info.type_id)) {
        type.info.add_or_replace_component(world, id);
    }

    const ScriptContext context = {world, id};
    for(const auto& [property, value] : values) {
        with_script_error_prefix(type.name, property->name, [&] { property->set(context, value); });
    }
}

static void remove_script_component(ecs::EntityWorld& world, ecs::EntityId id, const ScriptBindings::ComponentType& type) {
    if(world.is_component_required(id, type.info.type_id)) {
        for(const ecs::ComponentContainerBase* container : world.component_containers()) {
            const ecs::ComponentRuntimeInfo info = container->runtime_info();
            const bool requires_type = std::find(info.required.begin(), info.required.end(), type.info.type_id) != info.required.end();
            if(requires_type && world.has_component(id, info.type_id) && !world.is_removal_pending(id, info.type_id)) {
                throw ScriptBindingError(fmt("{} can not be removed: it is required by {}", type.name, info.clean_component_name()));
            }
        }
    }
    world.remove_component(id, type.info.type_id);
}

static int script_entity_namecall(lua_State* state) {
    const ScriptBindings& bindings = script_bindings(state);
    const ecs::EntityId id = check_script_entity(state, 1);
    const std::string_view method = lua_namecallatom(state, nullptr);

    ecs::EntityWorld& world = bindings.world();

    const auto check_type_index = [&] {
        if(!world.exists(id)) {
            throw ScriptBindingError("entity no longer exists");
        }
        return check_script_userdata<u32>(state, 2, ComponentTypeTag, "component type");
    };

    if(method == "exists") {
        lua_pushboolean(state, world.exists(id));
        return 1;
    }

    if(method == "has") {
        const ScriptBindings::ComponentType& type = bindings.component_type(check_type_index());
        lua_pushboolean(state, world.has_component(id, type.info.type_id));
        return 1;
    }

    if(method == "get") {
        const u32 type_index = check_type_index();
        if(world.has_component(id, bindings.component_type(type_index).info.type_id)) {
            push_script_userdata(state, ComponentTag, ScriptComponentHandle{id, type_index});
        } else {
            lua_pushnil(state);
        }
        return 1;
    }

    if(method == "add") {
        const u32 type_index = check_type_index();
        add_script_component(state, world, id, bindings.component_type(type_index));
        push_script_userdata(state, ComponentTag, ScriptComponentHandle{id, type_index});
        return 1;
    }

    if(method == "remove") {
        remove_script_component(world, id, bindings.component_type(check_type_index()));
        return 0;
    }

    throw ScriptBindingError(fmt("Entity has no method \"{}\"", method));
}

static int script_entity_index(lua_State* state) {
    throw ScriptBindingError(fmt("Entity has no property \"{}\"", check_script_name(state, 2)));
}

static int script_entity_eq(lua_State* state) {
    lua_pushboolean(state, check_script_entity(state, 1) == check_script_entity(state, 2));
    return 1;
}

static int script_entity_tostring(lua_State* state) {
    const ecs::EntityId id = check_script_entity(state, 1);
    ScriptBindings::push_value(state, fmt("Entity({}, v{})", id.index(), id.version()));
    return 1;
}


static int script_component_index(lua_State* state) {
    const auto [type, context] = check_script_component_ref(state);
    const std::string_view name = check_script_name(state, 2);

    if(const ScriptComponentApi::Property* property = type.api.find_property(name)) {
        const ScriptValue value = with_script_error_prefix(type.name, name, [&] { return property->get(context); });
        ScriptBindings::push_value(state, value);
        return 1;
    }
    if(type.api.find_method(name)) {
        throw ScriptBindingError(fmt("{}.{} is a method, use ':' to call it", type.name, name));
    }
    throw ScriptBindingError(fmt("{} has no property \"{}\"", type.name, name));
}

static int script_component_newindex(lua_State* state) {
    const auto [type, context] = check_script_component_ref(state);
    const std::string_view name = check_script_name(state, 2);

    const ScriptComponentApi::Property& property = find_writable_property(type, name);
    with_script_error_prefix(type.name, name, [&] { property.set(context, to_script_value(state, 3)); });
    return 0;
}

static int script_component_namecall(lua_State* state) {
    const auto [type, context] = check_script_component_ref(state);
    const std::string_view name = lua_namecallatom(state, nullptr);

    const ScriptComponentApi::Method* method = type.api.find_method(name);
    if(!method) {
        throw ScriptBindingError(fmt("{} has no method \"{}\"", type.name, name));
    }

    const ScriptValue result = with_script_error_prefix(type.name, name, [&] {
        core::SmallVector<ScriptValue, 8> args;
        for(int i = 2; i <= lua_gettop(state); ++i) {
            args.emplace_back(to_script_value(state, i));
        }
        return method->call(context, args);
    });
    ScriptBindings::push_value(state, result);
    return 1;
}

static int script_component_eq(lua_State* state) {
    const ScriptComponentHandle a = check_script_component(state, 1);
    const ScriptComponentHandle b = check_script_component(state, 2);
    lua_pushboolean(state, a.entity == b.entity && a.type == b.type);
    return 1;
}

static int script_component_tostring(lua_State* state) {
    ScriptBindings::push_value(state, check_script_component_ref(state).type.name);
    return 1;
}

static int script_component_type_tostring(lua_State* state) {
    const u32 type_index = check_script_userdata<u32>(state, 1, ComponentTypeTag, "component type");
    ScriptBindings::push_value(state, script_bindings(state).component_type(type_index).name);
    return 1;
}


static int script_quaternion_from_axis_angle(lua_State* state) {
    const math::Vec3 axis = to_script_value(state, 1).to<math::Vec3>();
    const float angle = to_script_value(state, 2).to<float>();
    if(axis.is_zero()) {
        throw ScriptBindingError("rotation axis is null");
    }
    ScriptBindings::push_value(state, math::Quaternion<>::from_axis_angle(axis, angle));
    return 1;
}

static int script_quaternion_index(lua_State* state) {
    const math::Quaternion<>& quat = check_script_quaternion(state, 1);
    const std::string_view name = check_script_name(state, 2);
    if(name == "axis") {
        ScriptBindings::push_value(state, quat.axis());
    } else if(name == "angle") {
        lua_pushnumber(state, 2.0 * std::acos(std::clamp(double(quat.w()), -1.0, 1.0)));
    } else {
        throw ScriptBindingError(fmt("Quaternion has no property \"{}\"", name));
    }
    return 1;
}

static int script_quaternion_mul(lua_State* state) {
    const math::Quaternion<>& a = check_script_quaternion(state, 1);
    if(lua_isvector(state, 2)) {
        ScriptBindings::push_value(state, a(to_script_value(state, 2).to<math::Vec3>()));
    } else {
        const math::Quaternion<> product = a * check_script_quaternion(state, 2);
        ScriptBindings::push_value(state, math::Quaternion<>(product.as_vec()));
    }
    return 1;
}

static int script_quaternion_eq(lua_State* state) {
    lua_pushboolean(state, check_script_quaternion(state, 1) == check_script_quaternion(state, 2));
    return 1;
}

static int script_quaternion_tostring(lua_State* state) {
    const math::Quaternion<>& quat = check_script_quaternion(state, 1);
    ScriptBindings::push_value(state, fmt("Quaternion({}, {}, {}, {})", quat.x(), quat.y(), quat.z(), quat.w()));
    return 1;
}


static void register_script_metatable(lua_State* state, ScriptBindings* bindings, int tag, std::string_view type_name, core::Span<luaL_Reg> methods) {
    lua_newtable(state);

    lua_pushlstring(state, type_name.data(), type_name.size());
    lua_setfield(state, -2, "__type");

    lua_pushliteral(state, "locked");
    lua_setfield(state, -2, "__metatable");

    for(const luaL_Reg& method : methods) {
        lua_pushlightuserdata(state, bindings);
        lua_pushcclosure(state, method.func, method.name, 1);
        lua_setfield(state, -2, method.name);
    }

    lua_setreadonly(state, -1, true);
    lua_setuserdatametatable(state, tag);
}



ScriptBindings::ScriptBindings(ecs::EntityWorld* world) : _world(world) {
    if(!_world) {
        return;
    }

    for(const ecs::ComponentContainerBase* container : _world->component_containers()) {
        const ecs::ComponentRuntimeInfo info = container->runtime_info();

        static constexpr std::string_view suffix = "Component";
        std::string_view name = info.clean_component_name();
        if(name.size() > suffix.size() && name.ends_with(suffix)) {
            name.remove_suffix(suffix.size());
        }

        ComponentType& type = _types.emplace_back(ComponentType{name, info, {}});
        container->bind_script(type.api);
    }
}

void ScriptBindings::register_globals(lua_State* state) {
    register_script_metatable(state, this, EntityTag, "Entity", std::array{
        luaL_Reg{"__namecall", script_function<script_entity_namecall>},
        luaL_Reg{"__index", script_function<script_entity_index>},
        luaL_Reg{"__eq", script_function<script_entity_eq>},
        luaL_Reg{"__tostring", script_function<script_entity_tostring>},
    });

    register_script_metatable(state, this, ComponentTag, "Component", std::array{
        luaL_Reg{"__namecall", script_function<script_component_namecall>},
        luaL_Reg{"__index", script_function<script_component_index>},
        luaL_Reg{"__newindex", script_function<script_component_newindex>},
        luaL_Reg{"__eq", script_function<script_component_eq>},
        luaL_Reg{"__tostring", script_function<script_component_tostring>},
    });

    register_script_metatable(state, this, ComponentTypeTag, "ComponentType", std::array{
        luaL_Reg{"__tostring", script_function<script_component_type_tostring>},
    });

    register_script_metatable(state, this, QuaternionTag, "Quaternion", std::array{
        luaL_Reg{"__index", script_function<script_quaternion_index>},
        luaL_Reg{"__mul", script_function<script_quaternion_mul>},
        luaL_Reg{"__eq", script_function<script_quaternion_eq>},
        luaL_Reg{"__tostring", script_function<script_quaternion_tostring>},
    });

    lua_newtable(state);
    lua_pushcfunction(state, script_function<script_quaternion_from_axis_angle>, "from_axis_angle");
    lua_setfield(state, -2, "from_axis_angle");
    lua_setglobal(state, "quat");

    for(usize i = 0; i != _types.size(); ++i) {
        const core::String& name = _types[i].name;

        const bool exists = lua_getglobal(state, name.data()) != LUA_TNIL;
        lua_pop(state, 1);
        if(exists) {
            log_msg(fmt("Component \"{}\" is not available to scripts: the name is already used", name), Log::Error);
            continue;
        }

        push_script_userdata(state, ComponentTypeTag, u32(i));
        lua_setglobal(state, name.data());
    }
}

void ScriptBindings::push_value(lua_State* state, const ScriptValue& value) {
    value.visit([state](const auto& v) {
        using type = std::remove_cvref_t<decltype(v)>;
        if constexpr(std::is_same_v<type, std::monostate>) {
            lua_pushnil(state);
        } else if constexpr(std::is_same_v<type, bool>) {
            lua_pushboolean(state, v);
        } else if constexpr(std::is_same_v<type, double>) {
            lua_pushnumber(state, v);
        } else if constexpr(std::is_same_v<type, core::String>) {
            lua_pushlstring(state, v.data(), v.size());
        } else if constexpr(std::is_same_v<type, math::Vec3>) {
            lua_pushvector(state, v.x(), v.y(), v.z());
        } else if constexpr(std::is_same_v<type, math::Quaternion<>>) {
            push_script_userdata(state, QuaternionTag, v);
        } else {
            static_assert(std::is_same_v<type, ecs::EntityId>);
            if(v.is_valid()) {
                push_script_userdata(state, EntityTag, v);
            } else {
                lua_pushnil(state);
            }
        }
    });
}

ecs::EntityWorld& ScriptBindings::world() const {
    if(!_world) {
        throw ScriptBindingError("script has no world");
    }
    return *_world;
}

const ScriptBindings::ComponentType& ScriptBindings::component_type(u32 index) const {
    return _types[index];
}

}
