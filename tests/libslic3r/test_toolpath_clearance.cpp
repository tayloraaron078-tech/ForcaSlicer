#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "libslic3r/libslic3r.h"
#include "libslic3r/Point.hpp"
#include "libslic3r/PrintheadClearance.hpp"
#include "libslic3r/ToolpathClearance.hpp"

#include <cmath>
#include <vector>

using namespace Slic3r;
using Catch::Matchers::WithinAbs;

namespace {

double radians(double degrees) { return degrees * PI / 180.; }

// The AD5M long nozzle with a 0.2 mm margin: the hex's underside 1.8 mm up out to 4.05 mm, the sock 11.3 mm up.
PrintheadProfile long_nozzle() { return PrintheadProfile({ { 0., 0. }, { 4.05, 1.8 }, { 4.05, 11.3 }, { 9.9, 11.3 } }); }

void travel(std::vector<ToolpathMove> &moves, const Vec3d &to) { moves.push_back({ to, false, 0. }); }
void extrude(std::vector<ToolpathMove> &moves, const Vec3d &to, double feedrate = 0.) { moves.push_back({ to, true, feedrate }); }

// Saw teeth along X, printed as one line in the air: up `height` over a short run, down again at `descent`.
std::vector<ToolpathMove> saw_teeth(double height, double descent, int teeth)
{
    std::vector<ToolpathMove> moves;
    travel(moves, Vec3d(0., 0., 0.2));
    double x = 0.;
    for (int i = 0; i < teeth; ++i) {
        x += height / std::tan(radians(60.));
        extrude(moves, Vec3d(x, 0., 0.2 + height));
        x += height / std::tan(descent);
        extrude(moves, Vec3d(x, 0., 0.2));
    }
    return moves;
}

} // namespace

TEST_CASE("Flat layers stacked on each other never come near the head", "[ToolpathClearance]")
{
    std::vector<ToolpathMove> moves;
    travel(moves, Vec3d(10., 0., 0.2));
    for (int layer = 0; layer < 20; ++layer) {
        const double z = 0.2 * (layer + 1);
        for (int k = 0; k <= 72; ++k)
            extrude(moves, Vec3d(10. * std::cos(2. * PI * k / 72.), 10. * std::sin(2. * PI * k / 72.), z));
    }
    const ToolpathClearance result = check_toolpath_clearance(moves, long_nozzle());
    CHECK(result.clear());
    CHECK(result.hits.empty());
    // Nothing printed ever stood higher than the tip.
    CHECK(std::isinf(result.min_spare));
}

TEST_CASE("A path may climb steeply but must come down gently", "[ToolpathClearance]")
{
    // Coming down at 15 degrees the strand just printed stays under the hex; at 40 degrees the hex reaches into it.
    // Going up at 60 degrees is fine either way: what was just printed is below the nozzle.
    const ToolpathClearance gentle = check_toolpath_clearance(saw_teeth(3., radians(15.), 5), long_nozzle());
    CHECK(gentle.clear());
    CHECK(gentle.min_spare > 0.);
    const ToolpathClearance steep = check_toolpath_clearance(saw_teeth(3., radians(40.), 5), long_nozzle());
    CHECK_FALSE(steep.clear());
    // Every way down hits the plastic laid just before it (moves 2, 4, ... are the ways down). The steep strand
    // behind is also still in the hex's way as the next climb starts.
    std::vector<bool> hit_move(steep.hits.empty() ? 0 : steep.hits.back().move + 1, false);
    for (const ToolpathHit &hit : steep.hits) {
        hit_move[hit.move] = true;
        CHECK(hit.material.z() > hit.nozzle.z());
        CHECK(hit.overlap > 0.);
    }
    for (size_t down = 2; down <= 10; down += 2) {
        REQUIRE(down < hit_move.size());
        CHECK(hit_move[down]);
    }
    CHECK(steep.hit_moves >= 5);
    CHECK(steep.min_spare < 0.);
}

TEST_CASE("A stitch onto earlier plastic is excused only when asked", "[ToolpathClearance]")
{
    // A line at 1 mm, then the nozzle comes straight down onto its end and presses 0.1 mm into it.
    std::vector<ToolpathMove> moves;
    travel(moves, Vec3d(-5., 0., 1.));
    extrude(moves, Vec3d(0., 0., 1.));
    travel(moves, Vec3d(0., 0., 3.));
    travel(moves, Vec3d(0., 0., 0.9));
    CHECK_FALSE(check_toolpath_clearance(moves, long_nozzle()).clear());
    ToolpathClearanceSettings settings;
    settings.stitch_radius = 0.6;
    settings.stitch_depth  = 0.15;
    CHECK(check_toolpath_clearance(moves, long_nozzle(), settings).clear());
    // Pressing deeper than the stitch allows is a hit again.
    moves.back().position.z() = 0.7;
    CHECK_FALSE(check_toolpath_clearance(moves, long_nozzle(), settings).clear());
}

TEST_CASE("A travel through a tall wall is caught", "[ToolpathClearance]")
{
    std::vector<ToolpathMove> moves;
    // A wall along Y at X = 5, 12 mm tall.
    for (int layer = 0; layer < 60; ++layer) {
        const double z = 0.2 * (layer + 1);
        travel(moves, Vec3d(5., -10., z));
        extrude(moves, Vec3d(5., 10., z));
    }
    // Low across the plate, past the wall.
    travel(moves, Vec3d(-10., 0., 2.));
    travel(moves, Vec3d(20., 0., 2.));
    const ToolpathClearance result = check_toolpath_clearance(moves, long_nozzle());
    REQUIRE_FALSE(result.clear());
    CHECK(result.hits.back().move == moves.size() - 1);
    // Up and over it is fine.
    moves.pop_back();
    moves.back().position.z() = 12.5;
    travel(moves, Vec3d(20., 0., 12.5));
    CHECK(check_toolpath_clearance(moves, long_nozzle()).clear());
}

TEST_CASE("An unknown printhead outline checks nothing", "[ToolpathClearance]")
{
    CHECK(check_toolpath_clearance(saw_teeth(3., radians(60.), 3), PrintheadProfile()).clear());
}

TEST_CASE("Toolpath stats measure slopes, Z speed and size", "[ToolpathClearance]")
{
    std::vector<ToolpathMove> moves;
    travel(moves, Vec3d(0., 0., 1.));
    extrude(moves, Vec3d(10., 0., 1. + 10. * std::tan(radians(30.))), 10.); // up at 30 degrees, 10 mm/s
    extrude(moves, Vec3d(20., 0., 1.), 10.);                                  // down at 30 degrees
    extrude(moves, Vec3d(30., 0., 1. - 10. * std::tan(radians(10.))), 10.); // down at 10 degrees
    travel(moves, Vec3d(30., 5., 3.));
    const ToolpathStats stats = toolpath_stats(moves);
    CHECK_THAT(stats.steepest_rise, WithinAbs(radians(30.), 1e-9));
    CHECK_THAT(stats.steepest_descent, WithinAbs(radians(30.), 1e-9));
    CHECK_THAT(stats.max_z_speed, WithinAbs(10. * std::sin(radians(30.)), 1e-9));
    CHECK_THAT(stats.extruded_length, WithinAbs(2. * 10. / std::cos(radians(30.)) + 10. / std::cos(radians(10.)), 1e-9));
    CHECK_THAT(stats.max.x(), WithinAbs(30., 1e-9));
    CHECK_THAT(stats.max.y(), WithinAbs(5., 1e-9));
    CHECK_THAT(stats.min.z(), WithinAbs(1. - 10. * std::tan(radians(10.)), 1e-9));
}

TEST_CASE("A steep move is slowed so its Z part stays under the limit", "[ToolpathClearance]")
{
    const Vec3d a(0., 0., 0.);
    const Vec3d b(3., 0., 4.); // 5 mm long, 4 mm of it in Z
    // 50 mm/s would move Z at 40 mm/s; capped to 8 mm/s of Z the move runs at 10 mm/s.
    CHECK_THAT(limit_feedrate_by_z(a, b, 50., 8.), WithinAbs(10., 1e-9));
    // Already slow enough, flat, or no limit: unchanged.
    CHECK_THAT(limit_feedrate_by_z(a, b, 5., 8.), WithinAbs(5., 1e-9));
    CHECK_THAT(limit_feedrate_by_z(a, Vec3d(5., 0., 0.), 50., 8.), WithinAbs(50., 1e-9));
    CHECK_THAT(limit_feedrate_by_z(a, b, 50., 0.), WithinAbs(50., 1e-9));
}
