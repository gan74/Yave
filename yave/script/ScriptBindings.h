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
#ifndef YAVE_SCRIPT_SCRIPTBINDINGS_H
#define YAVE_SCRIPT_SCRIPTBINDINGS_H

#include "ScriptBinder.h"

#include <yave/ecs/ComponentRuntimeInfo.h>

struct lua_State;

namespace yave {

class ScriptBindings : NonMovable {
    public:
        struct ComponentType {
            core::String name;
            ecs::ComponentRuntimeInfo info;
            ScriptComponentApi api;
        };

        explicit ScriptBindings(ecs::EntityWorld* world);

        void register_globals(lua_State* state);

        static void push_value(lua_State* state, const ScriptValue& value);

        ecs::EntityWorld& world() const;
        const ComponentType& component_type(u32 index) const;

    private:
        ecs::EntityWorld* _world = nullptr;
        core::Vector<ComponentType> _types;
};

}

#endif // YAVE_SCRIPT_SCRIPTBINDINGS_H
