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

#include "RigidBodyComponent.h"

#include <yave/ecs/ComponentInspector.h>
#include <yave/script/ScriptBinder.h>
#include <yave/systems/JoltPhysicsSystem.h>

namespace yave {

static constexpr std::array<std::string_view, 3> body_type_names = {"Static", "Kinematic", "Dynamic"};

void RigidBodyComponent::inspect(ecs::ComponentInspector* inspector) {
    inspector->inspect("Type", _type, body_type_names);
}

void RigidBodyComponent::bind_script(ScriptBinder<RigidBodyComponent>& binder) {
    binder.property("type",
        [](const RigidBodyComponent& body) { return body_type_names[usize(body._type)]; },
        [](RigidBodyComponent& body, std::string_view name) {
            const auto it = std::find(body_type_names.begin(), body_type_names.end(), name);
            if(it == body_type_names.end()) {
                throw ScriptBindingError(fmt("unknown body type \"{}\"", name));
            }
            body.set_type(Type(it - body_type_names.begin()));
        }
    );
    binder.method("add_impulse", [](const ScriptContext& context, const RigidBodyComponent&, const math::Vec3& impulse) {
        JoltPhysicsSystem* physics = context.world.find_system<JoltPhysicsSystem>();
        if(!physics) {
            throw ScriptBindingError("physics system is not available");
        }
        physics->add_impulse(context.entity, impulse);
    });
}

}
