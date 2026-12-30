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

    template<typename S>
    S& system() const;
};

template<typename T>
struct ScriptComponentAccess {
    const T* (*get)(const ecs::EntityWorld&, ecs::EntityId) = nullptr;
    T* (*get_mut)(ecs::EntityWorld&, ecs::EntityId) = nullptr;

    const T& component(const ScriptContext& context) const {
        return check(get(context.world, context.entity));
    }

    T& component_mut(const ScriptContext& context) const {
        return check(get_mut(context.world, context.entity));
    }

    private:
        template<typename C>
        static C& check(C* component) {
            if(!component) {
                throw ScriptBindingError("component no longer exists");
            }
            return *component;
        }
};


struct ScriptComponentApi {
    struct Property {
        core::String name;
        std::function<ScriptValue(const ScriptContext&)> get;
        std::function<void(const ScriptContext&, const ScriptValue&)> set;
    };

    struct Method {
        core::String name;
        std::function<ScriptValue(const ScriptContext&, core::Span<ScriptValue>)> call;
    };

    core::Vector<Property> properties;
    core::Vector<Method> methods;

    const Property* find_property(std::string_view name) const {
        const auto it = std::find_if(properties.begin(), properties.end(), [&](const Property& p) { return p.name == name; });
        return it == properties.end() ? nullptr : &*it;
    }

    const Method* find_method(std::string_view name) const {
        const auto it = std::find_if(methods.begin(), methods.end(), [&](const Method& m) { return m.name == name; });
        return it == methods.end() ? nullptr : &*it;
    }
};


namespace detail {
template<bool Context, typename Component, typename... Args>
struct ScriptSignature {
    static constexpr bool with_context = Context;
    static constexpr bool is_const = std::is_const_v<std::remove_reference_t<Component>>;
    using args_t = std::tuple<std::remove_cvref_t<Args>...>;
};

template<typename F>
struct ScriptFreeFunction;

template<typename Ret, typename Component, typename... Args>
struct ScriptFreeFunction<Ret(Component&, Args...)> : ScriptSignature<false, Component, Args...> {};

template<typename Ret, typename Component, typename... Args>
struct ScriptFreeFunction<Ret(const ScriptContext&, Component&, Args...)> : ScriptSignature<true, Component, Args...> {};

template<typename F>
struct ScriptFunction : ScriptFreeFunction<typename function_traits<F>::func_type> {};

template<typename Ret, typename Component, typename... Args>
struct ScriptFunction<Ret(Component::*)(Args...)> : ScriptSignature<false, Component, Args...> {};

template<typename Ret, typename Component, typename... Args>
struct ScriptFunction<Ret(Component::*)(Args...) const> : ScriptSignature<false, const Component, Args...> {};
}


template<typename T>
class ScriptBinder : NonMovable {
    public:
        ScriptBinder(ScriptComponentApi& api, const ScriptComponentAccess<T>& access) : _api(api), _access(access) {
        }

        template<typename M, typename C> requires(std::is_base_of_v<C, T> && !std::is_function_v<M>)
        void property(std::string_view name, M C::*member) {
            add_property(name,
                [member, access = _access](const ScriptContext& context) -> ScriptValue { return access.component(context).*member; },
                [member, access = _access](const ScriptContext& context, const ScriptValue& value) {
                    M converted = value.to<M>();
                    access.component_mut(context).*member = std::move(converted);
                }
            );
        }

        template<typename G> requires(!std::is_member_object_pointer_v<G>)
        void property(std::string_view name, G getter) {
            add_property(name, make_getter(getter), {});
        }

        template<typename G, typename S>
        void property(std::string_view name, G getter, S setter) {
            static_assert(std::tuple_size_v<typename detail::ScriptFunction<S>::args_t> == 1, "Setters must take a single value");
            add_property(name, make_getter(getter), [setter, access = _access](const ScriptContext& context, const ScriptValue& value) { invoke(setter, access, context, value); });
        }

        template<typename F>
        void method(std::string_view name, F func) {
            check_name(name);
            _api.methods.emplace_back(ScriptComponentApi::Method{name, [func, access = _access](const ScriptContext& context, core::Span<ScriptValue> args) { return invoke(func, access, context, args); }});
        }

    private:
        template<typename G>
        auto make_getter(G getter) const {
            static_assert(detail::ScriptFunction<G>::is_const, "Getters must not modify the component");
            static_assert(std::tuple_size_v<typename detail::ScriptFunction<G>::args_t> == 0, "Getters must not take any argument");
            return [getter, access = _access](const ScriptContext& context) { return invoke(getter, access, context, {}); };
        }

        template<typename F>
        static ScriptValue invoke(const F& func, const ScriptComponentAccess<T>& access, const ScriptContext& context, core::Span<ScriptValue> values) {
            using signature = detail::ScriptFunction<F>;
            using args_t = typename signature::args_t;
            static constexpr usize arg_count = std::tuple_size_v<args_t>;

            if(values.size() != arg_count) {
                throw ScriptBindingError(fmt("expected {} arguments, got {}", arg_count, values.size()));
            }

            args_t args = [&]<usize... I>(std::index_sequence<I...>) {
                return args_t{values[I].template to<std::tuple_element_t<I, args_t>>()...};
            }(std::make_index_sequence<arg_count>{});

            auto& component = [&]() -> auto& {
                if constexpr(signature::is_const) {
                    return access.component(context);
                } else {
                    return access.component_mut(context);
                }
            }();

            return std::apply([&](auto&... unpacked) -> ScriptValue {
                const auto call = [&]() -> decltype(auto) {
                    if constexpr(signature::with_context) {
                        return std::invoke(func, context, component, unpacked...);
                    } else {
                        return std::invoke(func, component, unpacked...);
                    }
                };

                if constexpr(std::is_void_v<decltype(call())>) {
                    call();
                    return {};
                } else {
                    return call();
                }
            }, args);
        }

        void add_property(std::string_view name, std::function<ScriptValue(const ScriptContext&)> getter, std::function<void(const ScriptContext&, const ScriptValue&)> setter) {
            check_name(name);
            _api.properties.emplace_back(ScriptComponentApi::Property{name, std::move(getter), std::move(setter)});
        }

        void check_name(std::string_view name) const {
            y_always_assert(!_api.find_property(name) && !_api.find_method(name), "Script binding is already defined");
        }

        ScriptComponentApi& _api;
        ScriptComponentAccess<T> _access;
};

}

#endif // YAVE_SCRIPT_SCRIPTBINDER_H
