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
#ifndef YAVE_ECS_ECS_H
#define YAVE_ECS_ECS_H

#include <yave/yave.h>

#include <y/utils/traits.h>
#include <y/core/Span.h>

#include <compare>

namespace yave {
namespace ecs {

enum class ComponentTypeIndex : u32 {
    invalid_index = u32(-1),
};

namespace detail {
ComponentTypeIndex next_type_index();

template<typename T>
inline const ComponentTypeIndex type_index_v = next_type_index();
}


template<typename T>
ComponentTypeIndex type_index() {
    static_assert(!std::is_const_v<T> && !std::is_reference_v<T>);
    return detail::type_index_v<T>;
}

class TickId {
    public:
        TickId next() const {
            TickId n = *this;
            ++n._value;
            return n;
        }

        std::strong_ordering operator<=>(const TickId& other) const {
            return _value <=> other._value;
        }

        bool operator==(const TickId&) const = default;
        bool operator!=(const TickId&) const = default;

    private:
        u64 _value = 0;
};


class EntityId {
    public:
        EntityId() = default;

        explicit EntityId(u32 index, u32 version = 0) : _index(index), _version(version) {
        }

        static EntityId dummy(u32 index = 0) {
            return EntityId(index, u32(-1));
        }

        static EntityId from_u64(u64 id) {
            const EntityId e(u32(id >> 32), u32(id));
            y_debug_assert(e.as_u64() == id);
            return e;
        }

        void invalidate() {
            _index = invalid_index;
        }

        void make_valid(u32 index) {
            _index = index;
            ++_version;
        }

        u32 index() const {
            return _index;
        }

        u32 version() const {
            return _version;
        }

        bool is_valid() const {
            return _index != invalid_index;
        }

        u64 as_u64() const {
            return (u64(_index) << 32) | _version;
        }

        auto operator<=>(const EntityId&) const = default;

    private:
        static constexpr u32 invalid_index = u32(-1);

        u32 _index = invalid_index;
        u32 _version = 0;
};



struct RegisterComponentTag {};

template<typename Component, typename... SystemTypes>
class RegisterComponent : RegisterComponentTag {
    public:
        using registered_component_type = Component;

        // EntityWorld.inl
        static inline void register_component_type(System*);

    private:
        // EntityWorld.inl
        // Taking the address forces the definition to be instantiated
        static const bool registered;
        static_assert(force_ct<&registered>());
};

template<typename... ComponentTypes>
struct RequireComponent {
    static core::Span<ComponentTypeIndex> required_component_types() {
        static const std::array<ComponentTypeIndex, sizeof...(ComponentTypes)> types = {type_index<ComponentTypes>()... };
        return types;
    }
};







template<typename T>
concept Inspectable = requires(T comp) {
    comp.inspect(static_cast<ComponentInspector*>(nullptr));
};

template<typename T>
concept Scriptable = requires(ScriptBinder<T>& binder) {
    T::bind_script(binder);
};

template<typename T>
concept Registerable = requires(T comp) {
    comp.register_component_type(static_cast<System*>(nullptr));
};

template<typename T>
concept HasRequiredComponents = requires(T comp) {
    T::required_component_types();
};

}
}

template<>
struct std::hash<yave::ecs::EntityId> : std::hash<y::u64> {
    auto operator()(const yave::ecs::EntityId& id) const {
        return hash<y::u64>::operator()(id.as_u64());
    }
};




#endif // YAVE_ECS_ECS_H

