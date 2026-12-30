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
#ifndef YAVE_SCRIPT_SCRIPTVALUE_H
#define YAVE_SCRIPT_SCRIPTVALUE_H

#include <yave/ecs/ecs.h>

#include <y/core/String.h>
#include <y/math/Quaternion.h>
#include <y/math/Vec.h>
#include <y/utils/format.h>

#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <variant>

namespace yave {

class ScriptBindingError : public std::runtime_error {
    public:
        explicit ScriptBindingError(std::string_view message) : std::runtime_error(std::string(message)) {
        }
};


class ScriptValue {
    using Storage = std::variant<std::monostate, bool, double, core::String, math::Vec3, math::Quaternion<>, ecs::EntityId>;

    template<typename T>
    static constexpr bool is_number = std::is_arithmetic_v<T> && !std::is_same_v<T, bool>;

    template<typename T>
    static constexpr bool is_string = std::is_convertible_v<const T&, std::string_view>;

    template<typename T>
    static constexpr bool is_direct = std::is_same_v<T, bool> || std::is_same_v<T, math::Vec3> || std::is_same_v<T, math::Quaternion<>> || std::is_same_v<T, ecs::EntityId>;

    public:
        ScriptValue() = default;

        template<typename T> requires(is_number<T> || is_string<T> || is_direct<T>)
        ScriptValue(const T& value) {
            if constexpr(is_direct<T>) {
                _value.template emplace<T>(value);
            } else if constexpr(is_number<T>) {
                static_assert(std::is_floating_point_v<T> || sizeof(T) <= sizeof(u32), "Integer type can not be represented exactly");
                _value.template emplace<double>(double(value));
            } else {
                _value.template emplace<core::String>(std::string_view(value));
            }
        }

        bool is_nil() const {
            return std::holds_alternative<std::monostate>(_value);
        }

        std::string_view type_name() const {
            static constexpr std::array<std::string_view, std::variant_size_v<Storage>> names = {
                "nil", "boolean", "number", "string", "vector", "Quaternion", "Entity"
            };
            return names[_value.index()];
        }

        template<typename F>
        decltype(auto) visit(F&& func) const {
            return std::visit(y_fwd(func), _value);
        }

        template<typename T>
        T to() const {
            if constexpr(std::is_same_v<T, ecs::EntityId>) {
                return is_nil() ? ecs::EntityId() : get<ecs::EntityId>();
            } else if constexpr(is_direct<T>) {
                return get<T>();
            } else if constexpr(std::is_floating_point_v<T>) {
                return T(get<double>());
            } else if constexpr(is_number<T>) {
                const double value = get<double>();
                constexpr double min = double(std::numeric_limits<T>::min());
                constexpr double max = double(std::numeric_limits<T>::max());
                static_assert(sizeof(T) <= sizeof(u32), "Integer type can not be represented exactly");
                if(!(value >= min && value <= max) || std::floor(value) != value) {
                    throw ScriptBindingError(fmt("expected an integer between {} and {}, got {}", min, max, value));
                }
                return T(value);
            } else {
                static_assert(std::is_constructible_v<T, std::string_view>, "Unsupported type");
                return T(get<core::String>().view());
            }
        }

    private:
        template<typename T>
        const T& get() const {
            if(const T* value = std::get_if<T>(&_value)) {
                return *value;
            }
            throw ScriptBindingError(fmt("expected {}, got {}", ScriptValue(T()).type_name(), type_name()));
        }

        Storage _value;
};

}

#endif // YAVE_SCRIPT_SCRIPTVALUE_H
