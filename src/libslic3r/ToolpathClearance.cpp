#include "ToolpathClearance.hpp"

#include "PrintheadClearance.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <unordered_map>
#include <vector>

namespace Slic3r {

namespace {

// Printed plastic, sorted into square columns as wide as the head's reach and, inside a column, into 1 mm bands of
// height. A query only reads the columns around the nozzle and only the bands above the tip, so the plastic of the
// layers below - nearly all of it in any print - is never touched.
class PrintedPlastic
{
public:
    explicit PrintedPlastic(double column) : m_column(column) {}

    void add(const Vec3d &p)
    {
        Column &column = m_columns[key(cell(p.x()), cell(p.y()))];
        const int band = std::max(0, int(std::floor(p.z() / BAND)));
        if (size_t(band) >= column.bands.size())
            column.bands.resize(size_t(band) + 1);
        column.bands[size_t(band)].push_back(p);
        column.top = std::max(column.top, p.z());
    }

    // Calls visit(p) for every point within `radius` (in XY) of `at` that stands higher than `at`.
    template<typename Visit> void visit_above(const Vec3d &at, double radius, Visit &&visit) const
    {
        const int64_t cx = cell(at.x());
        const int64_t cy = cell(at.y());
        const int     lowest_band = std::max(0, int(std::floor(at.z() / BAND)));
        const double  r2 = radius * radius;
        for (int64_t ix = cx - 1; ix <= cx + 1; ++ix)
            for (int64_t iy = cy - 1; iy <= cy + 1; ++iy) {
                const auto it = m_columns.find(key(ix, iy));
                if (it == m_columns.end() || it->second.top <= at.z())
                    continue;
                const Column &column = it->second;
                for (size_t band = size_t(lowest_band); band < column.bands.size(); ++band)
                    for (const Vec3d &p : column.bands[band])
                        if (p.z() > at.z() && (p.head<2>() - at.head<2>()).squaredNorm() <= r2)
                            visit(p);
            }
    }

private:
    static constexpr double BAND = 1.;

    struct Column
    {
        std::vector<std::vector<Vec3d>> bands;
        double                          top = -std::numeric_limits<double>::infinity();
    };

    int64_t cell(double v) const { return int64_t(std::floor(v / m_column)); }
    static uint64_t key(int64_t x, int64_t y) { return (uint64_t(uint32_t(x)) << 32) | uint64_t(uint32_t(y)); }

    double                               m_column;
    std::unordered_map<uint64_t, Column> m_columns;
};

} // namespace

ToolpathClearance check_toolpath_clearance(const std::vector<ToolpathMove> &moves, const PrintheadProfile &head,
                                           const ToolpathClearanceSettings &settings)
{
    ToolpathClearance out;
    if (head.empty() || moves.empty())
        return out;

    const double   step  = std::max(0.01, settings.step);
    const double   reach = std::max(head.rings().back().radius, step);
    PrintedPlastic plastic(std::max(reach, 2.));

    for (size_t move_id = 0; move_id < moves.size(); ++move_id) {
        const ToolpathMove &move = moves[move_id];
        const Vec3d         from = move_id == 0 ? move.position : moves[move_id - 1].position;
        const Vec3d         way  = move.position - from;
        const size_t        n    = std::max<size_t>(1, size_t(std::ceil(way.norm() / step)));
        bool                hit  = false;
        ToolpathHit         deepest{ move_id, Vec3d::Zero(), Vec3d::Zero(), 0. };
        if (move.extrudes && move_id > 0)
            plastic.add(from);
        for (size_t k = (move_id == 0 ? 0 : 1); k <= n; ++k) {
            const Vec3d nozzle = from + way * (double(k) / double(n));
            plastic.visit_above(nozzle, reach, [&](const Vec3d &p) {
                const double r     = (p.head<2>() - nozzle.head<2>()).norm();
                const double above = p.z() - nozzle.z();
                if (r <= settings.stitch_radius && above <= settings.stitch_depth)
                    return;
                const double spare = head.height_at(r) - above;
                out.min_spare = std::min(out.min_spare, spare);
                if (spare < -1e-6 && -spare > deepest.overlap) {
                    hit     = true;
                    deepest = { move_id, nozzle, p, -spare };
                }
            });
            // The plastic laid on the way to here is behind the nozzle when it moves on.
            if (move.extrudes)
                plastic.add(nozzle);
        }
        if (hit) {
            ++out.hit_moves;
            if (out.hits.size() < settings.max_hits)
                out.hits.push_back(deepest);
        }
    }
    return out;
}

ToolpathStats toolpath_stats(const std::vector<ToolpathMove> &moves)
{
    ToolpathStats stats;
    if (moves.empty())
        return stats;
    stats.min = stats.max = moves.front().position;
    for (size_t i = 1; i < moves.size(); ++i) {
        const Vec3d  &a = moves[i - 1].position;
        const Vec3d  &b = moves[i].position;
        stats.min       = stats.min.cwiseMin(b);
        stats.max       = stats.max.cwiseMax(b);
        const Vec3d   d = b - a;
        const double  length = d.norm();
        if (length <= 0.)
            continue;
        if (moves[i].feedrate > 0.)
            stats.max_z_speed = std::max(stats.max_z_speed, std::abs(d.z()) / length * moves[i].feedrate);
        if (! moves[i].extrudes)
            continue;
        stats.extruded_length += length;
        const double slope = std::atan2(std::abs(d.z()), d.head<2>().norm());
        if (d.z() < 0.)
            stats.steepest_descent = std::max(stats.steepest_descent, slope);
        else if (d.z() > 0.)
            stats.steepest_rise = std::max(stats.steepest_rise, slope);
    }
    return stats;
}

double limit_feedrate_by_z(const Vec3d &from, const Vec3d &to, double feedrate, double max_z_speed)
{
    const double length = (to - from).norm();
    const double dz     = std::abs(to.z() - from.z());
    if (feedrate <= 0. || max_z_speed <= 0. || length <= 0. || dz <= 0.)
        return feedrate;
    const double z_speed = feedrate * dz / length;
    return z_speed <= max_z_speed ? feedrate : feedrate * max_z_speed / z_speed;
}

} // namespace Slic3r
