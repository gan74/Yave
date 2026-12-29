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

#include "WorldWorkspace.h"

#include "editor.h"

#include <editor/widgets/RuntimeView.h>

#include <yave/assets/AssetLoader.h>
#include <yave/systems/AssetLoaderSystem.h>
#include <yave/systems/SceneSystem.h>

#include <y/core/Chrono.h>
#include <y/io2/File.h>
#include <y/serde3/archives.h>
#include <y/utils/log.h>
#include <y/utils/format.h>

namespace editor {

editor_action("Refresh assets", [](WorldWorkspace* ws) { ws->grab_reloaded(); })

editor_action(ICON_FA_PLAY " Run snapshot", [](WorldWorkspace* ws) { ws->run_snapshot(); })

WorldWorkspace::WorldWorkspace() :
        _world(std::make_unique<EditorWorld>(asset_loader())),
        _job_system(std::make_unique<concurrent::JobSystem>()),
        _debug_drawer(std::make_unique<DirectDraw>()) {

    load();
    create_default_scene_view();
}

WorldWorkspace::~WorldWorkspace() {
    /*_scene_view = nullptr;
    _default_scene_view = {};
    _world = nullptr;
    _debug_drawer = nullptr;
    _job_system = nullptr;*/
}

std::string_view WorldWorkspace::name() const {
    return "World";
}

void WorldWorkspace::update() {
    y_profile();

    _world->tick(*_job_system);
    _world->process_deferred_changes();
}

void WorldWorkspace::post_update() {
    y_profile();

    if(_deferred_actions & Save) {
        save_world_deferred();
    }

    if(_deferred_actions & Load) {
        load_world_deferred();
    }

    if(_deferred_actions & New) {
        _world = std::make_unique<EditorWorld>(asset_loader());
        create_default_scene_view();
    }

    _deferred_actions = None;
}

void WorldWorkspace::save() {
    _deferred_actions |= Save;
}

void WorldWorkspace::load() {
    _deferred_actions |= Load;
}

void WorldWorkspace::run_snapshot() {
    y_profile();

    io2::Buffer buffer;
    {
        core::DebugTimer _("Serialize world");
        serde3::WritableArchive arc(buffer);
        _world->save_state(arc).expected("Unable to serialize world");
    }
    add_top_level_widget<RuntimeView>(std::move(buffer), scene_view().camera());
}

void WorldWorkspace::grab_reloaded() {
    if(AssetLoaderSystem* system = _world->find_system<AssetLoaderSystem>()) {
        system->grab_reloaded();
    }
}

EditorWorld& WorldWorkspace::world() {
    return *_world;
}

const EditorWorld& WorldWorkspace::world() const {
    return *_world;
}

const Scene& WorldWorkspace::scene() const {
    const Scene* sce = _world->find_system<SceneSystem>()->scene();
    y_debug_assert(sce);
    return *sce;
}

void WorldWorkspace::set_scene_view(SceneView* scene) {
    if(!scene) {
        _scene_view = &_default_scene_view;
    } else {
        _scene_view = scene;
    }
}

void WorldWorkspace::unset_scene_view(SceneView* scene) {
    if(_scene_view == scene) {
        set_scene_view(nullptr);
    }
}

const SceneView& WorldWorkspace::scene_view() const {
    y_debug_assert(_scene_view);
    return *_scene_view;
}

DirectDraw& WorldWorkspace::debug_drawer() {
    return *_debug_drawer;
}

void WorldWorkspace::create_default_scene_view() {
    _default_scene_view = SceneView(&scene());
    set_scene_view(nullptr);
}

void WorldWorkspace::save_world_deferred() {
    y_profile();

    core::DebugTimer _("Save world");

    io2::Buffer buffer;
    serde3::WritableArchive arc(buffer);
    if(auto r = _world->save_state(arc); !r) {
        log_msg(fmt("Unable to save world: {}", serde3::error_msg(r.error())), Log::Error);
        return;
    }

    buffer.reset();
    if(!io2::File::copy_atomic(buffer, app_settings().editor.world_file)) {
        log_msg("Unable to write world file", Log::Error);
        return;
    }

    log_msg("World saved");
}

void WorldWorkspace::load_world_deferred() {
    y_profile();

    core::DebugTimer _("Load world");

    auto file = io2::File::open(app_settings().editor.world_file);
    if(!file) {
        log_msg("Unable to open world file", Log::Error);
        return;
    }

    auto world = std::make_unique<EditorWorld>(asset_loader());

    serde3::ReadableArchive arc(file.unwrap(), serde3::DeserializationFlags::DontPropagatePolyFailure);
    if(auto r = world->load_state(arc); !r) {
        const char* member_name = r.error().member ? r.error().member : "unknown member";
        log_msg(fmt("Unable to load world: {} (for {})", serde3::error_msg(r.error()), member_name), Log::Error);
        return;
    } else if(r.unwrap() == serde3::Success::Partial) {
        log_msg("World was only partially loaded", Log::Warning);
    }

    _world = std::move(world);
    create_default_scene_view();

    log_msg("World loaded");
}

}
