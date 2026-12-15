#pragma once

#include <libslic3r/GCode/DesignedToolpath.hpp>

#include <pybind11/pytypes.h>

#include <string>

namespace Slic3r {

// A designed toolpath from its steps as a Python list of tuples, the form orca.host.toolpath.export_gcode() and
// forca_toolpath.Design use: ("move", x, y, z, volume, speed[, feature[, width[, height]]]), ("dwell", seconds),
// ("fan", 0..1), ("temp", celsius[, wait[, relative]]), ("retract"[, mm]), ("unretract",), ("layer", height),
// ("comment", text). Throws pybind11::value_error naming the step that is wrong.
DesignedToolpath designed_toolpath_from_python(const pybind11::iterable &steps, const std::string &name, double max_z_speed,
                                               double stitch_radius, double stitch_depth);

} // namespace Slic3r
