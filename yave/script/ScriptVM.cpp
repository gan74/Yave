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

#include "ScriptVM.h"
#include "ScriptBindings.h"

#include <y/utils/format.h>
#include <y/utils/log.h>

#include <lua.h>
#include <lualib.h>
#include <luacode.h>

#include <algorithm>
#include <cstdlib>

namespace yave {

static std::string_view to_string_view(lua_State* state, int index) {
    usize len = 0;
    const char* str = lua_tolstring(state, index, &len);
    return str ? std::string_view(str, len) : std::string_view();
}

static bool push_script_function(lua_State* state, std::string_view name) {
    lua_pushlstring(state, name.data(), name.size());
    return lua_rawget(state, LUA_GLOBALSINDEX) == LUA_TFUNCTION;
}

static int script_print(lua_State* state) {
    const int arg_count = lua_gettop(state);

    luaL_where(state, 1);
    core::String message = to_string_view(state, -1);
    lua_pop(state, 1);

    for(int i = 1; i <= arg_count; ++i) {
        luaL_tolstring(state, i, nullptr);
        if(i > 1) {
            message.push_back('\t');
        }
        message += to_string_view(state, -1);
        lua_pop(state, 1);
    }

    log_msg(message);
    return 0;
}

static core::String pop_script_error(lua_State* state) {
    y_defer(lua_pop(state, 1));

    if(lua_isstring(state, -1)) {
        return to_string_view(state, -1);
    }
    return fmt_to_owned("Error object is a {} value", luaL_typename(state, -1));
}



core::Result<ScriptBytecode, ScriptError> ScriptBytecode::compile(std::string_view source, std::string_view name) {
    y_profile();

    usize size = 0;
    char* data = luau_compile(source.data(), source.size(), nullptr, &size);
    y_defer(std::free(data));

    y_always_assert(data && size, "Unable to allocate script bytecode");

    if(!data[0]) {
        return core::Err(ScriptError{ScriptError::Type::Compilation, fmt_to_owned("{}{}", name, std::string_view(data + 1, size - 1))});
    }

    ScriptBytecode bytecode;
    bytecode._name = name;
    bytecode._data = core::FixedArray<char>(size);
    std::copy_n(data, size, bytecode._data.data());
    return core::Ok(std::move(bytecode));
}

const core::String& ScriptBytecode::name() const {
    return _name;
}

bool ScriptBytecode::is_empty() const {
    return _data.is_empty();
}



ScriptInstance::~ScriptInstance() {
    if(_vm) {
        lua_unref(_vm->_state, _thread_ref);
        --_vm->_instance_count;
    }
}

ScriptInstance::ScriptInstance(ScriptInstance&& other) {
    swap(other);
}

ScriptInstance& ScriptInstance::operator=(ScriptInstance&& other) {
    swap(other);
    return *this;
}

void ScriptInstance::swap(ScriptInstance& other) {
    std::swap(_vm, other._vm);
    std::swap(_thread, other._thread);
    std::swap(_thread_ref, other._thread_ref);
}

bool ScriptInstance::is_null() const {
    return !_vm;
}

bool ScriptInstance::has_function(std::string_view name) const {
    if(is_null()) {
        return false;
    }

    lua_rawcheckstack(_thread, 1);
    const bool found = push_script_function(_thread, name);
    lua_pop(_thread, 1);
    return found;
}

core::Result<void, ScriptError> ScriptInstance::call_with_values(std::string_view name, core::Span<ScriptValue> args) {
    if(!has_function(name)) {
        return core::Err(ScriptError{ScriptError::Type::Runtime, fmt_to_owned("Function \"{}\" does not exist", name)});
    }

    lua_rawcheckstack(_thread, int(args.size()) + 1);
    push_script_function(_thread, name);
    for(const ScriptValue& arg : args) {
        ScriptBindings::push_value(_thread, arg);
    }
    return _vm->protected_call(_thread, int(args.size()));
}



ScriptVM::ScriptVM() : ScriptVM(static_cast<ecs::EntityWorld*>(nullptr)) {
}

ScriptVM::ScriptVM(ecs::EntityWorld& world) : ScriptVM(&world) {
}

ScriptVM::ScriptVM(ecs::EntityWorld* world) : _bindings(std::make_unique<ScriptBindings>(world)) {
    _state = luaL_newstate();
    y_always_assert(_state, "Unable to create script VM");

    luaL_openlibs(_state);

    lua_pushcfunction(_state, script_print, "print");
    lua_setglobal(_state, "print");

    _bindings->register_globals(_state);

    luaL_sandbox(_state);

    lua_callbacks(_state)->userdata = this;
    lua_callbacks(_state)->interrupt = &ScriptVM::interrupt;
}

ScriptVM::~ScriptVM() {
    y_always_assert(!_instance_count, "Script instances must be destroyed before their VM");
    lua_close(_state);
}

void ScriptVM::set_time_budget(core::Duration budget) {
    _time_budget = budget;
}

core::Result<ScriptInstance, ScriptError> ScriptVM::create_instance(const ScriptBytecode& bytecode) {
    y_profile();

    if(bytecode.is_empty()) {
        return core::Err(ScriptError{ScriptError::Type::Compilation, "Script is empty"});
    }

    ScriptInstance instance;
    {
        lua_rawcheckstack(_state, 1);
        instance._thread = lua_newthread(_state);
        instance._thread_ref = lua_ref(_state, -1);
        instance._vm = this;
        ++_instance_count;
        lua_pop(_state, 1);
    }

    luaL_sandboxthread(instance._thread);

    const core::String chunk_name = fmt_to_owned("={}", bytecode.name());
    if(luau_load(instance._thread, chunk_name.data(), bytecode._data.data(), bytecode._data.size(), 0) != LUA_OK) {
        return core::Err(ScriptError{ScriptError::Type::Compilation, pop_script_error(instance._thread)});
    }

    y_try(protected_call(instance._thread, 0));

    return core::Ok(std::move(instance));
}

void ScriptVM::interrupt(lua_State* state, int gc) {
    if(gc >= 0) {
        return;
    }

    ScriptVM* vm = static_cast<ScriptVM*>(lua_callbacks(state)->userdata);

    if(!vm->_timed_out) {
        if(++vm->_interrupt_count % 16 || vm->_timer.elapsed() < vm->_time_budget) {
            return;
        }
        vm->_timed_out = true;
    }

    lua_rawcheckstack(state, 2);
    luaL_where(state, 0);
    lua_pushliteral(state, "script exceeded its time budget");
    lua_concat(state, 2);
    lua_error(state);
}

core::Result<void, ScriptError> ScriptVM::protected_call(lua_State* thread, int arg_count) {
    y_profile();

    const bool is_root = !_running;
    if(is_root) {
        _running = true;
        _timed_out = false;
        _timer.start();
    }
    y_defer(if(is_root) { _running = false; });

    const int status = lua_pcall(thread, arg_count, 0, 0);

    if(status != LUA_OK) {
        return core::Err(ScriptError{_timed_out ? ScriptError::Type::Timeout : ScriptError::Type::Runtime, pop_script_error(thread)});
    }

    if(_timed_out) {
        return core::Err(ScriptError{ScriptError::Type::Timeout, "script exceeded its time budget"});
    }

    return core::Ok();
}

}

