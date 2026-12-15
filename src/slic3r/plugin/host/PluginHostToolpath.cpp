// orca.host.toolpath: designed toolpaths (docs/HLSD/designed-toolpaths.md). A Python template builds a path as a list of
// steps; Forca turns it into G-code for the selected printer and filament, checks it against the printhead, writes it
// and can open it in the G-code preview.

#include "PluginHostToolpath.hpp"
#include "PluginHostBindings.hpp"

#include <libslic3r/Exception.hpp>
#include <libslic3r/ExtrusionEntity.hpp>
#include <libslic3r/GCode/DesignedToolpath.hpp>
#include <libslic3r/Point.hpp>
#include <libslic3r/PresetBundle.hpp>
#include <libslic3r/PrintConfig.hpp>
#include <libslic3r/ToolpathClearance.hpp>
#include <libslic3r/Utils.hpp>
#include <libslic3r/libslic3r.h>
#include <slic3r/GUI/GUI.hpp>
#include <slic3r/GUI/Plater.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>

namespace py = pybind11;

namespace Slic3r {
namespace {

constexpr size_t MAX_LISTED_HITS = 20;

double number(const py::tuple &t, size_t i, double fallback = 0.)
{
    return i < t.size() && !t[i].is_none() ? t[i].cast<double>() : fallback;
}

// One step from its tuple: ("move", x, y, z, volume, speed[, role[, width[, height]]]), ("dwell", seconds),
// ("fan", 0..1), ("temp", celsius[, wait[, relative]]), ("retract"[, mm]), ("unretract",), ("layer", height),
// ("comment", text).
DesignedStep parse_step(const py::handle &item, size_t index)
{
    const py::tuple t = py::reinterpret_borrow<py::object>(item).cast<py::tuple>();
    if (t.size() == 0)
        throw py::value_error("Step " + std::to_string(index) + " is empty");
    const std::string kind = t[0].cast<std::string>();
    DesignedStep      step;
    if (kind == "move") {
        if (t.size() < 6)
            throw py::value_error("Step " + std::to_string(index) + ": a move is (\"move\", x, y, z, volume, speed[, role[, width[, height]]])");
        step.type     = DesignedStep::Type::Move;
        step.position = Vec3d(number(t, 1), number(t, 2), number(t, 3));
        step.volume   = number(t, 4);
        step.speed    = number(t, 5);
        if (t.size() > 6 && !t[6].is_none()) {
            const std::string role = t[6].cast<std::string>();
            step.role              = ExtrusionEntity::string_to_role(role);
            if (step.role == erNone)
                throw py::value_error("Step " + std::to_string(index) + ": \"" + role +
                                      "\" is not a feature name (use e.g. \"Outer wall\", \"Bottom surface\", \"Bridge\", \"Brim\")");
        }
        step.width  = number(t, 7);
        step.height = number(t, 8);
    } else if (kind == "dwell") {
        step.type  = DesignedStep::Type::Dwell;
        step.value = number(t, 1);
    } else if (kind == "fan") {
        step.type  = DesignedStep::Type::Fan;
        step.value = number(t, 1);
    } else if (kind == "temp") {
        step.type     = DesignedStep::Type::Temperature;
        step.value    = number(t, 1);
        step.wait     = t.size() > 2 && t[2].cast<bool>();
        step.relative = t.size() > 3 && t[3].cast<bool>();
    } else if (kind == "retract") {
        step.type  = DesignedStep::Type::Retract;
        step.value = number(t, 1);
    } else if (kind == "unretract") {
        step.type = DesignedStep::Type::Unretract;
    } else if (kind == "layer") {
        step.type  = DesignedStep::Type::Layer;
        step.value = number(t, 1);
    } else if (kind == "comment") {
        step.type = DesignedStep::Type::Comment;
        step.text = t.size() > 1 ? t[1].cast<std::string>() : std::string();
    } else
        throw py::value_error("Step " + std::to_string(index) + ": unknown step \"" + kind +
                              "\" (move, dwell, fan, temp, retract, unretract, layer, comment)");
    return step;
}

} // namespace

DesignedToolpath designed_toolpath_from_python(const py::iterable &steps, const std::string &name, double max_z_speed,
                                               double stitch_radius, double stitch_depth)
{
    DesignedToolpath path;
    path.name          = name;
    path.max_z_speed   = max_z_speed;
    path.stitch_radius = stitch_radius;
    path.stitch_depth  = stitch_depth;
    for (const py::handle item : steps)
        path.steps.push_back(parse_step(item, path.steps.size()));
    return path;
}

namespace {

py::tuple xyz(const Vec3d &p) { return py::make_tuple(p.x(), p.y(), p.z()); }

py::dict report(const DesignedGCode &result, const std::string &path)
{
    py::dict out;
    out["path"]       = path;
    out["clear"]      = result.clearance.clear();
    out["head_known"] = result.head_known;
    out["hit_moves"]  = result.clearance.hit_moves;
    out["min_spare"]  = std::isinf(result.clearance.min_spare) ? py::object(py::none()) : py::object(py::float_(result.clearance.min_spare));
    py::list hits;
    for (size_t i = 0; i < std::min(MAX_LISTED_HITS, result.clearance.hits.size()); ++i) {
        const ToolpathHit &hit = result.clearance.hits[i];
        py::dict           h;
        h["move"]     = hit.move;
        h["nozzle"]   = xyz(hit.nozzle);
        h["material"] = xyz(hit.material);
        h["overlap"]  = hit.overlap;
        hits.append(h);
    }
    out["hits"]   = hits;
    out["origin"] = py::make_tuple(result.origin.x(), result.origin.y());
    py::dict stats;
    stats["steepest_descent_deg"] = result.stats.steepest_descent * 180. / PI;
    stats["steepest_rise_deg"]    = result.stats.steepest_rise * 180. / PI;
    stats["max_z_speed"]          = result.stats.max_z_speed;
    stats["extruded_length"]      = result.stats.extruded_length;
    stats["min"]                  = xyz(result.stats.min);
    stats["max"]                  = xyz(result.stats.max);
    out["stats"] = stats;
    return out;
}

py::dict export_gcode(const py::iterable &steps, const std::string &path, const std::string &name, double max_z_speed,
                      double stitch_radius, double stitch_depth, bool allow_hits)
{
    host_bindings::require_main_thread("export_gcode");
    // The file is written from C++, so raise the audit event Python's open(path, "w") raises: the script gets the
    // same deny list, permissions and prompt as for writing the file itself.
    if (PySys_Audit("open", "ssi", path.c_str(), "w", 0) < 0)
        throw py::error_already_set();
    const DesignedToolpath   toolpath = designed_toolpath_from_python(steps, name, max_z_speed, stitch_radius, stitch_depth);
    const DynamicPrintConfig config   = host_bindings::current_preset_bundle()->full_config();
    try {
        return report(export_designed_toolpath(toolpath, config, path, allow_hits), path);
    } catch (const Slic3r::RuntimeError &e) {
        throw py::value_error(e.what());
    }
}

void preview(const std::string &path)
{
    host_bindings::require_main_thread("preview");
    if (PySys_Audit("open", "ssi", path.c_str(), "r", 0) < 0)
        throw py::error_already_set();
    host_bindings::current_plater()->load_gcode(GUI::from_u8(path));
}

} // namespace

void host_bindings::register_toolpath(py::module_& host)
{
    auto toolpath = host.def_submodule("toolpath", "Designed toolpaths: G-code from a path a script designs, not from a model");
    toolpath.def("export_gcode", &export_gcode, py::arg("steps"), py::arg("path"), py::arg("name") = std::string(),
                 py::arg("max_z_speed") = 0., py::arg("stitch_radius") = 0., py::arg("stitch_depth") = 0.,
                 py::arg("allow_hits") = false,
                 "Write G-code for the selected printer, filament and process from a designed path. steps is a list of "
                 "tuples: (\"move\", x, y, z, volume_mm3, speed_mm_s[, feature[, width[, height]]]) with x, y around the "
                 "bed's centre and volume 0 for a travel (the first move must be one), (\"dwell\", seconds), (\"fan\", "
                 "0..1), (\"temp\", celsius[, wait[, relative]]) where relative adds celsius to the filament's "
                 "printing temperature, (\"retract\"[, mm]), (\"unretract\",), (\"layer\", height) to mark "
                 "a layer for the preview, (\"comment\", text). Forca adds the printer's start and end G-code, the "
                 "filament's flow ratio, the Z offset, a Z speed limit (max_z_speed, else the printer's) and the MD5 "
                 "line when the printer wants one. The printhead check runs on the whole path; stitch_radius and "
                 "stitch_depth excuse joints pressed into plastic on purpose. When the head would hit plastic the file is "
                 "not written and ValueError says where, unless allow_hits. Returns a dict: path, clear, head_known, "
                 "hit_moves, min_spare, hits (the first 20), origin, stats.");
    toolpath.def(
        "templates_dir", []() { return resources_dir() + "/toolpath_templates"; },
        "The folder of the templates that come with Forca, and of forca_toolpath, the helpers they are built with: put it "
        "on sys.path to import them.");
    toolpath.def("preview", &preview, py::arg("path"),
                 "Open a G-code file in the G-code preview. This starts a new project: Forca asks first when the current "
                 "one has unsaved changes.");
}

} // namespace Slic3r
