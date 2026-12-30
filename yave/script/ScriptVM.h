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
#ifndef YAVE_SCRIPT_SCRIPTVM_H
#define YAVE_SCRIPT_SCRIPTVM_H

#include "ScriptValue.h"

#include <y/core/Chrono.h>
#include <y/core/FixedArray.h>
#include <y/core/Result.h>
#include <y/core/Span.h>
#include <y/core/String.h>

#include <array>
#include <memory>
#include <string_view>

struct lua_State;

namespace yave {

struct ScriptError {
    enum class Type {
        Compilation,
        Runtime,
        Timeout,
    };

    Type type = Type::Runtime;
    core::String message;
};


class ScriptBytecode {
    public:
        ScriptBytecode() = default;

        static core::Result<ScriptBytecode, ScriptError> compile(std::string_view source, std::string_view name);

        const core::String& name() const;
        bool is_empty() const;

    private:
        friend class ScriptVM;

        core::String _name;
        core::FixedArray<char> _data;
};


class ScriptInstance : NonCopyable {
    public:
        ScriptInstance() = default;
        ~ScriptInstance();

        ScriptInstance(ScriptInstance&& other);
        ScriptInstance& operator=(ScriptInstance&& other);

        bool is_null() const;

        bool has_function(std::string_view name) const;

        template<typename... Args>
        core::Result<void, ScriptError> call(std::string_view name, const Args&... args) {
            const std::array<ScriptValue, sizeof...(Args)> values = {ScriptValue(args)...};
            return call_with_values(name, values);
        }

    private:
        friend class ScriptVM;

        core::Result<void, ScriptError> call_with_values(std::string_view name, core::Span<ScriptValue> args);

        void swap(ScriptInstance& other);

        ScriptVM* _vm = nullptr;
        lua_State* _thread = nullptr;
        int _thread_ref = 0;
};


class ScriptVM : NonMovable {
    public:
        static constexpr core::Duration default_time_budget = core::Duration::milliseconds(250.0);

        ScriptVM();
        explicit ScriptVM(ecs::EntityWorld& world);
        ~ScriptVM();

        void set_time_budget(core::Duration budget);

        core::Result<ScriptInstance, ScriptError> create_instance(const ScriptBytecode& bytecode);

    private:
        friend class ScriptInstance;

        explicit ScriptVM(ecs::EntityWorld* world);

        static void interrupt(lua_State* state, int gc);

        core::Result<void, ScriptError> protected_call(lua_State* thread, int arg_count);

        std::unique_ptr<ScriptBindings> _bindings;
        lua_State* _state = nullptr;

        core::Duration _time_budget = default_time_budget;
        core::StopWatch _timer;
        u32 _interrupt_count = 0;
        bool _running = false;
        bool _timed_out = false;

        usize _instance_count = 0;
};

}

#endif // YAVE_SCRIPT_SCRIPTVM_H

