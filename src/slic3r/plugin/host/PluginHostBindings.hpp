#pragma once

#include <pybind11/pybind11.h>

namespace Slic3r {
class PresetBundle;
namespace GUI { class Plater; }
} // namespace Slic3r

// Internal to plugin/host/: the per-domain registrars of the `orca.host`
// surface, one per translation unit, called by PluginHost::RegisterBindings.
namespace Slic3r::host_bindings {

void register_geometry(pybind11::module_& host); // PluginHostGeometry.cpp
void register_mesh(pybind11::module_& host);     // PluginHostMesh.cpp
void register_presets(pybind11::module_& host);  // PluginHostPresets.cpp
void register_model(pybind11::module_& host);    // PluginHostModel.cpp
void register_app(pybind11::module_& host);      // PluginHostApp.cpp
void register_slicing(pybind11::module_& host);  // PluginHostSlicing.cpp
void register_plugin(pybind11::module_& host);  // PluginHost.cpp
void register_toolpath(pybind11::module_& host); // PluginHostToolpath.cpp

// The live app, for registrars that need it (PluginHostApp.cpp). Each throws std::runtime_error when it is not
// available: before the GUI is up, or (require_main_thread) when called off the UI thread.
GUI::Plater*  current_plater();
PresetBundle* current_preset_bundle();
void          require_main_thread(const char* function_name);
void register_tools(pybind11::module_& host);   // PluginHostTools.cpp

} // namespace Slic3r::host_bindings
