#pragma once

#include "Point.hpp"

#include <cstddef>
#include <limits>
#include <vector>

namespace Slic3r {

class PrintheadProfile;

// Forca: checks a finished toolpath, in print order, against the printhead's outline. It is the one check every
// path that leaves the layer plane goes through, whoever made the path: a designed toolpath, a G-code file from
// another program, a wavy vase. The question is the one PrintheadProfile answers for a single point, asked for
// every position the nozzle passes: is any plastic printed before this moment standing inside the head's outline?
//
// Printed plastic is taken to stand as high as the nozzle tip was when it laid it (the bead is under the tip).
// Only plastic out to the outline's last ring is looked at; beyond it the printer's extruder clearance settings
// apply, as they do for printing objects one by one.

// One move of the toolpath: the nozzle tip goes from the previous move's position to `position`.
struct ToolpathMove
{
    Vec3d  position = Vec3d::Zero();
    bool   extrudes = false; // the move lays plastic along its way
    double feedrate = 0.;    // mm/s; 0 when not known
};

struct ToolpathClearanceSettings
{
    // The nozzle's way and the printed plastic are both sampled at least this often along a move, mm.
    double step = 0.5;
    // Where a path fuses a new strand onto plastic printed before (a lattice node pressed onto a peak), the nozzle
    // goes into that plastic on purpose. Plastic within this radius of the nozzle and no more than this depth above
    // the tip is taken to be such a joint and not counted. Both 0 by default: nothing is excused.
    double stitch_radius = 0.;
    double stitch_depth  = 0.;
    // At most this many hits are listed (the count of moves with a hit is always complete).
    size_t max_hits = 1000;
};

struct ToolpathHit
{
    size_t move;     // index of the move during which the head reaches the plastic
    Vec3d  nozzle;   // where the nozzle tip is then
    Vec3d  material; // the printed plastic it reaches
    double overlap;  // how far into the plastic the outline reaches, mm (> 0)
};

struct ToolpathClearance
{
    // The deepest hit of each move that has one, in print order, at most max_hits of them.
    std::vector<ToolpathHit> hits;
    // Moves with a hit.
    size_t hit_moves = 0;
    // The smallest gap between the outline and any printed plastic standing higher than the tip, mm. Negative when
    // the head reaches into plastic; infinity when nothing ever stood higher than the tip within reach.
    double min_spare = std::numeric_limits<double>::infinity();

    bool clear() const { return hit_moves == 0; }
};

// An empty outline (not known) checks nothing and reports the path clear: callers decide whether that is allowed.
ToolpathClearance check_toolpath_clearance(const std::vector<ToolpathMove> &moves, const PrintheadProfile &head,
                                           const ToolpathClearanceSettings &settings = {});

// Figures that tell whether a toolpath suits the printer, apart from the head's outline.
struct ToolpathStats
{
    double steepest_descent = 0.; // radians below horizontal, of a move that extrudes going down
    double steepest_rise    = 0.; // radians above horizontal, of a move that extrudes going up
    double max_z_speed      = 0.; // mm/s, of the moves whose feedrate is known
    double extruded_length  = 0.; // mm of path that lays plastic
    Vec3d  min = Vec3d::Zero();   // the box around every position
    Vec3d  max = Vec3d::Zero();
};

ToolpathStats toolpath_stats(const std::vector<ToolpathMove> &moves);

// The feed rate (mm/s) for a move from `from` to `to` that keeps its Z component at or under `max_z_speed`. The
// Z axis is the slowest on most printers (on bed-slinger Z printers it lifts the bed), so a steep move is slowed as
// a whole instead of arriving late on Z. Returns `feedrate` unchanged when it is already slow enough, or when
// either speed is not positive.
double limit_feedrate_by_z(const Vec3d &from, const Vec3d &to, double feedrate, double max_z_speed);

} // namespace Slic3r
