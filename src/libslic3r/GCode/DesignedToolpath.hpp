#pragma once

#include "../ExtrusionEntity.hpp"
#include "../Point.hpp"
#include "../ToolpathClearance.hpp"
#include "../TriangleMesh.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Slic3r {

class DynamicPrintConfig;

// Forca: a designed toolpath is a print described as the nozzle's own path, not as a model: every point the tip goes
// to, how much plastic it lays on the way and how fast, with pauses, fan and temperature changes in between. A
// template (a Python script) designs it from a handful of numbers; Forca turns it into G-code for the selected
// printer and filament. Paths like these leave the layer plane on purpose (strands in the air, waves, leaning
// walls), so every one of them goes through the printhead check before it is written.
//
// What the design owns: the path, its speeds, extrusion volumes, pauses, fan and temperature changes. What Forca
// adds: the printer's start and end G-code (with the filament's temperatures), the filament's flow ratio and
// diameter, the G-code flavour, the Z offset, the Z speed limit, the printhead check and the MD5 line.

struct DesignedStep
{
    enum class Type
    {
        Move,        // the tip goes to `position`, laying `volume` mm^3 of plastic on the way (0: a travel)
        Dwell,       // wait `value` seconds
        Fan,         // part cooling fan at `value` (0..1)
        Temperature, // nozzle to `value` degrees C (to the filament's printing temperature plus `value` when
                     // `relative`), waiting for it when `wait`
        Retract,     // pull the filament back `value` mm (0: the filament's retraction length)
        Unretract,   // push back what the last retract pulled
        Layer,       // a new layer starts here, `value` mm thick: marks the layers of the preview
        Comment,     // `text` as a G-code comment
    };

    Type        type = Type::Move;
    Vec3d       position = Vec3d::Zero(); // Move: mm, around the design's origin, which goes to the bed's centre
    double      volume = 0.;              // Move: mm^3
    double      speed = 0.;               // Move: mm/s; a travel at 0 goes at the printer's travel speed
    ExtrusionRole role = erExternalPerimeter; // Move: the feature the preview shows it as
    double      width = 0.;               // Move: bead width and height for the preview, mm (0: not given)
    double      height = 0.;
    double      value = 0.;               // see Type
    bool        wait = false;             // Temperature
    bool        relative = false;         // Temperature
    std::string text;                     // Comment
};

struct DesignedToolpath
{
    std::string               name;
    std::vector<DesignedStep> steps;
    // Moves are slowed so their Z part stays at or under this, mm/s. 0: the printer's Z speed limit.
    double max_z_speed = 0.;
    // Joints the design fuses on purpose (a node pressed onto the strand below), excused by the printhead check.
    double stitch_radius = 0.;
    double stitch_depth  = 0.;
    // Where the design's XY goes on the bed (a turn and a shift: an object's place on the plate). Not set: the design's
    // origin goes to the centre of the printable area.
    std::optional<Transform2d> placement;
};

// The template a designed toolpath object was made from and the values it was made with: enough to make the path
// again. Stored on the object (ModelObject::forca_toolpath) as JSON.
struct DesignedToolpathRecipe
{
    std::string                                  template_id; // the template's module name, e.g. "crown_vase"
    std::vector<std::pair<std::string, double>>  values;      // every parameter's value, in the template's order

    std::string                                  to_json() const;
    // Empty when `json` is not a recipe.
    static std::optional<DesignedToolpathRecipe> from_json(const std::string &json);
};

// A closed mesh around the path, in the design's coordinates, from the bed (z = 0) to the path's top: what a designed
// toolpath object shows on the plate, and what places it, arranges it and checks it against the bed. It follows the
// path's outline layer by layer (the convex outline of each height band), so a vase looks like a vase.
TriangleMesh designed_toolpath_outline(const DesignedToolpath &path);

struct DesignedGCode
{
    std::string       gcode;
    ToolpathClearance clearance;
    ToolpathStats     stats;     // of the path as placed on the bed
    Vec2d             origin;    // where the design's (0, 0) went on the bed
    bool              head_known = false; // the printer has a printhead outline, so the check meant something
};

// Turns `path` into G-code for the printer, filament and print settings in `config` (a full config, as presets
// give). Throws Slic3r::RuntimeError when the path is empty, has an extrusion without a speed, or leaves the
// printable area or height, and Slic3r::PlaceholderParserError when the start or end G-code cannot be filled in.
// The G-code starts with the MD5 line when the printer wants one (gcode_md5_header).
DesignedGCode designed_toolpath_gcode(const DesignedToolpath &path, const DynamicPrintConfig &config);

// As designed_toolpath_gcode(), then writes the G-code to `out_path`.
// Refuses to write, throwing Slic3r::RuntimeError, when the printhead would hit printed plastic, unless `allow_hits`.
DesignedGCode export_designed_toolpath(const DesignedToolpath &path, const DynamicPrintConfig &config,
                                       const std::string &out_path, bool allow_hits = false);

} // namespace Slic3r
