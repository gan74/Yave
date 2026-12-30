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
#ifndef YAVE_SCRIPT_SCRIPTBINDER_H
#define YAVE_SCRIPT_SCRIPTBINDER_H

#include "ScriptValue.h"

#include <y/core/Span.h>
#include <y/core/Vector.h>
#include <y/utils/traits.h>

#include <algorithm>
#include <functional>
#include <tuple>

namespace yave {

struct ScriptContext {
    ecs::EntityWorld& world;
    ecs::EntityId entity;
    ecs::ComponentTypeIndex type;

    const void* component() const;
    void* component_mut() const;
};


struct ScriptComponentApi {
    using Function = std::function<ScriptValue(const ScriptContext&, core::Span<ScriptValue>)>;

    struct Member {
        core::String name;
        Function get;
        Function set;
        Function call;
    };

    core::Vector<Member> members;

    const Member* find(std::string_view name) const {
        const auto it = std::find_if(members.begin(), members.end(), [&](const Member& m) { return m.name == name; });
        return it == members.end() ? nullptr : &*it;
    }
};


namespace detail {
template<typename F>
struct ScriptSignature {
    using type = typename function_traits<F>::func_type;
};

template<typename Ret, typename C, typename... Args>
struct ScriptSignature<Ret(C::*)(Args...)> {
    using type = Ret(C&, Args...);
};

template<typename Ret, typename C, typename... Args>
struct ScriptSignature<Ret(C::*)(Args...) const> {
    using type = Ret(const C&, Args...);
};
}


template<typename T>
class ScriptBinder : NonMovable {
    using Function = ScriptComponentApi::Function;

    public:
        explicit ScriptBinder(ScriptComponentApi& api) : _api(api) {
        }

        template<typename M, typename C> requires(std::is_base_of_v<C, T> && !std::is_function_v<M>)
        void property(std::string_view name, M C::*member) {
            property(name,
                [member](const T& component) -> const M& { return component.*member; },
                [member](T& component, const M& value) { component.*member = value; }
            );
        }

        template<typename G> requires(!std::is_member_object_pointer_v<G>)
        void property(std::string_view name, G getter) {
            static_assert(std::is_invocable_v<G, const T&>, "Getters must only take a const component");
            add_member(name).get = bind(getter);
        }

        template<typename G, typename S>
        void property(std::string_view name, G getter, S setter) {
            static_assert(function_traits<S>::arg_count == (std::is_member_function_pointer_v<S> ? 1 : 2), "Setters must take a single value");
            property(name, getter);
            _api.members.last().set = bind(setter);
        }

        template<typename F>
        void method(std::string_view name, F func) {
            add_member(name).call = bind(func);
        }

    private:
        template<typename F>
        static Function bind(F func) {
            return bind(func, std::type_identity<typename detail::ScriptSignature<F>::type>());
        }

        template<typename F, typename Ret, typename C, typename... Args>
        static Function bind(F func, std::type_identity<Ret(C&, Args...)>) {
            return bind([func](const ScriptContext&, C& component, Args... args) -> Ret { return std::invoke(func, component, args...); });
        }

        template<typename F, typename Ret, typename C, typename... Args>
        static Function bind(F func, std::type_identity<Ret(const ScriptContext&, C&, Args...)>) {
            return [func](const ScriptContext& context, core::Span<ScriptValue> values) -> ScriptValue {
                if(values.size() != sizeof...(Args)) {
                    throw ScriptBindingError(fmt("expected {} arguments, got {}", sizeof...(Args), values.size()));
                }

                return [&]<usize... I>(std::index_sequence<I...>) -> ScriptValue {
                    std::tuple<std::remove_cvref_t<Args>...> args{values[I].template to<std::remove_cvref_t<Args>>()...};
                    C& component = find_component<C>(context);
                    if constexpr(std::is_void_v<Ret>) {
                        func(context, component, std::get<I>(args)...);
                        return {};
                    } else {
                        return func(context, component, std::get<I>(args)...);
                    }
                }(std::index_sequence_for<Args...>());
            };
        }

        template<typename C>
        static C& find_component(const ScriptContext& context) {
            if constexpr(std::is_const_v<C>) {
                return *static_cast<const T*>(context.component());
            } else {
                return *static_cast<T*>(context.component_mut());
            }
        }

        ScriptComponentApi::Member& add_member(std::string_view name) {
            y_always_assert(!_api.find(name), "Script binding is already defined");
            return _api.members.emplace_back(ScriptComponentApi::Member{name, {}, {}, {}});
        }

        ScriptComponentApi& _api;
};

}
#endif // YAVE_SCRIPT_SCRIPTBINDER_H
