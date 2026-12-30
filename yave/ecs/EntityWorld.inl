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
#ifndef YAVE_ECS_ENTITYWORLD_INL
#define YAVE_ECS_ENTITYWORLD_INL

#ifndef YAVE_ECS_ENTITYWORLD_H
#error this file should not be included directly

// Just to help the IDE
#include "EntityWorld.h"
#endif

#include <yave/script/ScriptBinder.h>


namespace yave {
namespace ecs {

template<typename T>
std::unique_ptr<ComponentContainerBase> create_container() {
    return std::make_unique<ComponentContainer<traits::component_raw_type_t<T>>>();
}

template<typename T>
void create_or_replace_component(EntityWorld& world, EntityId id) {
    world.add_or_replace_component<T>(id);
}

template<typename T>
void ComponentContainer<T>::bind_script(ScriptComponentApi& api) const {
    unused(api);
    if constexpr(Scriptable<T>) {
        ScriptBinder<T> binder(api, {
            [](const EntityWorld& world, EntityId id) { return world.component<T>(id); },
            [](EntityWorld& world, EntityId id) { return world.component_mut<T>(id); }
        });
        T::bind_script(binder);
    }
}

template<typename... Ts>
auto SystemScheduler::prepare_argument(std::type_identity<EntityGroup<Ts...>>) const {
    y_debug_assert(_world);
    return [world = _world, provider = _world->get_or_create_group_provider<Ts...>()] {
        return world->create_group<Ts...>(provider);
    };
}

template<typename Component, typename... SystemTypes>
void RegisterComponent<Component, SystemTypes...>::register_component_type(System* system) {
    ([&] {
        if(SystemTypes* s = dynamic_cast<SystemTypes*>(system)) {
            s->template register_component_type<Component>();
        }
    }(), ...);
}

template<typename Component, typename... SystemTypes>
const bool RegisterComponent<Component, SystemTypes...>::registered = (unused(&ComponentRuntimeInfo::create<Component>), true);


template<typename T>
ComponentBox<T>::ComponentBox(T t) : _component(std::move(t)) {
}

template<typename T>
ComponentRuntimeInfo ComponentBox<T>::runtime_info() const {
    return ComponentRuntimeInfo::create<T>();
}

template<typename T>
void ComponentBox<T>::add_to(EntityWorld& world, EntityId id, const EntityIdMap& id_map) const {
    T* comp = world.add_or_replace_component<T>(id, _component);

    reflect::explore_recursive(*comp, [&](auto& m) {
        if constexpr(std::is_same_v<std::remove_cvref_t<decltype(m)>, EntityId>) {
            if(const auto it = id_map.find(m); it != id_map.end()) {
                m = it->second;
            }
        }
    });
}

template<typename T>
void ComponentBox<T>::add_or_replace(EntityWorld& world, EntityId id) const {
    world.add_or_replace_component<T>(id, _component);
}


}


template<typename S>
S& ScriptContext::system() const {
    if(S* sys = world.template find_system<S>()) {
        return *sys;
    }
    throw ScriptBindingError(fmt("{} is not available", clean_type_name<S>()));
}

}

#endif // YAVE_ECS_ENTITYWORLD_INL

