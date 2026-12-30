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

namespace yave {

enum ScriptUserdataTag : int {
    EntityTag = 1,
    ComponentTag,
    ComponentTypeTag,
    QuaternionTag,
};

struct ScriptComponentHandle {
    ecs::EntityId entity;
    const ScriptBindings::ComponentType* type = nullptr;

    bool operator==(const ScriptComponentHandle&) const = default;
};


template<typename T>
static void push_script_userdata(lua_State* state, int tag, const T& value) {
    static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>);
    ::new(lua_newuserdatataggedwithmetatable(state, sizeof(T), tag)) T(value);
}

template<typename T>
static const T& check_script_userdata(lua_State* state, int index, int tag) {
    return *static_cast<const T*>(luaL_checkudatatagged(state, index, tag));
}

static ecs::EntityId check_script_entity(lua_State* state, int index) {
    return check_script_userdata<ecs::EntityId>(state, index, EntityTag);
}

static const ScriptComponentHandle& check_script_component(lua_State* state, int index) {
    return check_script_userdata<ScriptComponentHandle>(state, index, ComponentTag);
}

static const ScriptBindings::ComponentType& check_script_component_type(lua_State* state, int index) {
    return *check_script_userdata<const ScriptBindings::ComponentType*>(state, index, ComponentTypeTag);
}

static const math::Quaternion<>& check_script_quaternion(lua_State* state, int index) {
    return check_script_userdata<math::Quaternion<>>(state, index, QuaternionTag);
}

static std::string_view check_script_name(lua_State* state, int index) {
    if(lua_type(state, index) != LUA_TSTRING) {
        throw ScriptBindingError(fmt("expected a name, got {}", std::string_view(luaL_typename(state, index))));
    }
    return ScriptBindings::to_string_view(state, index);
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

template<auto Check>
static int script_eq(lua_State* state) {
    lua_pushboolean(state, Check(state, 1) == Check(state, 2));
    return 1;
}

template<typename F>
static auto with_script_error_prefix(std::string_view type, std::string_view member, F&& func) {
    try {
        return func();
    } catch(const std::runtime_error& e) {
        throw ScriptBindingError(fmt_to_owned("{}.{}: {}", type, member, e.what()));
    }
}


static ScriptContext script_context(lua_State* state, const ScriptComponentHandle& handle) {
    return {script_bindings(state).world(), handle.entity, handle.type->type};
}

static void set_script_property(lua_State* state, const ScriptComponentHandle& handle, std::string_view name, int value_index) {
    const core::String& type_name = handle.type->name;
    const ScriptComponentApi::Member* member = handle.type->api.find(name);
    if(!member) {
        throw ScriptBindingError(fmt("{} has no property \"{}\"", type_name, name));
    }
    if(!member->set) {
        throw ScriptBindingError(fmt("{}.{} is read-only", type_name, name));
    }
    with_script_error_prefix(type_name, name, [&] { member->set(script_context(state, handle), to_script_value(state, value_index)); });
}

static int script_entity_namecall(lua_State* state) {
    ecs::EntityWorld& world = script_bindings(state).world();
    const ecs::EntityId id = check_script_entity(state, 1);
    const std::string_view method = lua_namecallatom(state, nullptr);

    const auto check_handle = [&] {
        if(!world.exists(id)) {
            throw ScriptBindingError("entity no longer exists");
        }
        return ScriptComponentHandle{id, &check_script_component_type(state, 2)};
    };

    if(method == "exists") {
        lua_pushboolean(state, world.exists(id));
        return 1;
    }

    if(method == "has") {
        lua_pushboolean(state, world.has_component(id, check_handle().type->type));
        return 1;
    }

    if(method == "get") {
        const ScriptComponentHandle handle = check_handle();
        if(world.has_component(id, handle.type->type)) {
            push_script_userdata(state, ComponentTag, handle);
        } else {
            lua_pushnil(state);
        }
        return 1;
    }

    if(method == "add") {
        const ScriptComponentHandle handle = check_handle();
        world.get_or_add_component(id, handle.type->type);
        if(!lua_isnoneornil(state, 3)) {
            luaL_checktype(state, 3, LUA_TTABLE);
            lua_pushnil(state);
            while(lua_next(state, 3)) {
                set_script_property(state, handle, check_script_name(state, -2), -1);
                lua_pop(state, 1);
            }
        }
        push_script_userdata(state, ComponentTag, handle);
        return 1;
    }

    if(method == "remove") {
        const ScriptComponentHandle handle = check_handle();
        if(const ecs::ComponentContainerBase* dependent = world.find_dependent(id, handle.type->type)) {
            throw ScriptBindingError(fmt("{} can not be removed: it is required by {}", handle.type->name, dependent->runtime_info().clean_component_name()));
        }
        world.remove_component(id, handle.type->type);
        return 0;
    }

    throw ScriptBindingError(fmt("Entity has no method \"{}\"", method));
}
static int script_entity_index(lua_State* state) {
    throw ScriptBindingError(fmt("Entity has no property \"{}\"", check_script_name(state, 2)));
}

static int script_entity_tostring(lua_State* state) {
    const ecs::EntityId id = check_script_entity(state, 1);
    ScriptBindings::push_value(state, fmt("Entity({}, v{})", id.index(), id.version()));
    return 1;
}


static int script_component_index(lua_State* state) {
    const ScriptComponentHandle& handle = check_script_component(state, 1);
    const std::string_view name = check_script_name(state, 2);
    const core::String& type_name = handle.type->name;

    const ScriptComponentApi::Member* member = handle.type->api.find(name);
    if(!member) {
        throw ScriptBindingError(fmt("{} has no property \"{}\"", type_name, name));
    }
    if(!member->get) {
        throw ScriptBindingError(fmt("{}.{} is a method, use ':' to call it", type_name, name));
    }

    ScriptBindings::push_value(state, with_script_error_prefix(type_name, name, [&] { return member->get(script_context(state, handle), {}); }));
    return 1;
}

static int script_component_newindex(lua_State* state) {
    set_script_property(state, check_script_component(state, 1), check_script_name(state, 2), 3);
    return 0;
}

static int script_component_namecall(lua_State* state) {
    const ScriptComponentHandle& handle = check_script_component(state, 1);
    const std::string_view name = lua_namecallatom(state, nullptr);
    const core::String& type_name = handle.type->name;

    const ScriptComponentApi::Member* member = handle.type->api.find(name);
    if(!member || !member->call) {
        throw ScriptBindingError(fmt("{} has no method \"{}\"", type_name, name));
    }

    ScriptBindings::push_value(state, with_script_error_prefix(type_name, name, [&] {
        core::SmallVector<ScriptValue, 8> args;
        for(int i = 2; i <= lua_gettop(state); ++i) {
            args.emplace_back(to_script_value(state, i));
        }
        return member->call(script_context(state, handle), args);
    }));
    return 1;
}

static int script_component_tostring(lua_State* state) {
    ScriptBindings::push_value(state, check_script_component(state, 1).type->name);
    return 1;
}

static int script_component_type_tostring(lua_State* state) {
    ScriptBindings::push_value(state, check_script_component_type(state, 1).name);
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
        lua_pushnumber(state, quat.angle());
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
        ScriptBindings::push_value(state, a * check_script_quaternion(state, 2));
    }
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



ScriptBindings::ScriptBindings(ecs::EntityWorld& world) : _world(world) {
    for(const ecs::ComponentContainerBase* container : _world.component_containers()) {
        const ecs::ComponentRuntimeInfo info = container->runtime_info();

        static constexpr std::string_view suffix = "Component";
        std::string_view name = info.clean_component_name();
        if(name.size() > suffix.size() && name.ends_with(suffix)) {
            name.remove_suffix(suffix.size());
        }

        ComponentType& type = _types.emplace_back(ComponentType{name, info.type_id, {}});
        container->bind_script(type.api);
    }
}

void ScriptBindings::register_globals(lua_State* state) {
    register_script_metatable(state, this, EntityTag, "Entity", std::array{
        luaL_Reg{"__namecall", script_function<script_entity_namecall>},
        luaL_Reg{"__index", script_function<script_entity_index>},
        luaL_Reg{"__eq", script_function<script_eq<check_script_entity>>},
        luaL_Reg{"__tostring", script_function<script_entity_tostring>},
    });

    register_script_metatable(state, this, ComponentTag, "Component", std::array{
        luaL_Reg{"__namecall", script_function<script_component_namecall>},
        luaL_Reg{"__index", script_function<script_component_index>},
        luaL_Reg{"__newindex", script_function<script_component_newindex>},
        luaL_Reg{"__eq", script_function<script_eq<check_script_component>>},
        luaL_Reg{"__tostring", script_function<script_component_tostring>},
    });

    register_script_metatable(state, this, ComponentTypeTag, "ComponentType", std::array{
        luaL_Reg{"__tostring", script_function<script_component_type_tostring>},
    });

    register_script_metatable(state, this, QuaternionTag, "Quaternion", std::array{
        luaL_Reg{"__index", script_function<script_quaternion_index>},
        luaL_Reg{"__mul", script_function<script_quaternion_mul>},
        luaL_Reg{"__eq", script_function<script_eq<check_script_quaternion>>},
        luaL_Reg{"__tostring", script_function<script_quaternion_tostring>},
    });

    lua_newtable(state);
    lua_pushcfunction(state, script_function<script_quaternion_from_axis_angle>, "from_axis_angle");
    lua_setfield(state, -2, "from_axis_angle");
    lua_setglobal(state, "quat");

    for(const ComponentType& type : _types) {
        const core::String& name = type.name;

        const bool exists = lua_getglobal(state, name.data()) != LUA_TNIL;
        lua_pop(state, 1);
        if(exists) {
            log_msg(fmt("Component \"{}\" is not available to scripts: the name is already used", name), Log::Error);
            continue;
        }

        push_script_userdata(state, ComponentTypeTag, &type);
        lua_setglobal(state, name.data());
    }
}

void ScriptBindings::push_value(lua_State* state, const ScriptValue& value) {
    value.visit(Overloaded{
        [&](std::monostate) { lua_pushnil(state); },
        [&](bool v) { lua_pushboolean(state, v); },
        [&](double v) { lua_pushnumber(state, v); },
        [&](const core::String& v) { lua_pushlstring(state, v.data(), v.size()); },
        [&](const math::Vec3& v) { lua_pushvector(state, v.x(), v.y(), v.z()); },
        [&](const math::Quaternion<>& v) { push_script_userdata(state, QuaternionTag, v); },
        [&](ecs::EntityId v) {
            if(v.is_valid()) {
                push_script_userdata(state, EntityTag, v);
            } else {
                lua_pushnil(state);
            }
        },
    });
}

std::string_view ScriptBindings::to_string_view(lua_State* state, int index) {
    usize len = 0;
    const char* str = lua_tolstring(state, index, &len);
    return str ? std::string_view(str, len) : std::string_view();
}

ecs::EntityWorld& ScriptBindings::world() const {
    return _world;
}



const void* ScriptContext::component() const {
    if(const void* component = std::as_const(world).component(entity, type)) {
        return component;
    }
    throw ScriptBindingError("component no longer exists");
}

void* ScriptContext::component_mut() const {
    if(void* component = world.component_mut(entity, type)) {
        return component;
    }
    throw ScriptBindingError("component no longer exists");
}

}
