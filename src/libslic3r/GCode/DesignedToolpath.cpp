#include "DesignedToolpath.hpp"

#include "CustomGCodeTemperature.hpp"
#include "GCodeProcessor.hpp"
#include "Md5Header.hpp"
#include "../BoundingBox.hpp"
#include "../Config.hpp"
#include "../Exception.hpp"
#include "../Extruder.hpp"
#include "../ExtrusionEntity.hpp"
#include "../GCodeWriter.hpp"
#include "../Geometry/ConvexHull.hpp"
#include "../PlaceholderParser.hpp"
#include "../Point.hpp"
#include "../Polygon.hpp"
#include "../PrintConfig.hpp"
#include "../PrintheadClearance.hpp"
#include "../ToolpathClearance.hpp"
#include "../TriangleMesh.hpp"
#include "../libslic3r.h"

#include <boost/nowide/fstream.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <ios>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Slic3r {

namespace {

// A move's position on the bed.
Vec3d on_bed(const DesignedStep &step, const Transform2d &placement)
{
    const Vec2d xy = placement * Vec2d(step.position.x(), step.position.y());
    return Vec3d(xy.x(), xy.y(), step.position.z());
}

std::string fmt_g(const char *format, double value)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), format, value);
    return buf;
}

std::string coord_text(const Vec3d &p) { return fmt_g("%.2f", p.x()) + ", " + fmt_g("%.2f", p.y()) + ", " + fmt_g("%.2f", p.z()); }

// Checks the path's shape and where it lands, and returns its moves in print order on the bed.
std::vector<ToolpathMove> placed_moves(const DesignedToolpath &path, const PrintConfig &config, const Transform2d &placement)
{
    std::vector<ToolpathMove> moves;
    for (const DesignedStep &step : path.steps)
        if (step.type == DesignedStep::Type::Move) {
            if (step.volume > 0. && step.speed <= 0.)
                throw RuntimeError("Move " + std::to_string(moves.size()) + " of the designed toolpath lays plastic but has no speed.");
            if (moves.empty() && step.volume > 0.)
                throw RuntimeError("A designed toolpath must start with a travel: where it starts laying plastic has to be known.");
            moves.push_back({ on_bed(step, placement), step.volume > 0., step.speed });
        }
    if (moves.empty())
        throw RuntimeError("The designed toolpath has no moves.");

    Polygon bed;
    for (const Vec2d &p : config.printable_area.values)
        bed.points.emplace_back(scaled<coord_t>(p.x()), scaled<coord_t>(p.y()));
    const double height = config.printable_height.value;
    for (const ToolpathMove &move : moves) {
        const Vec3d &p = move.position;
        if ((bed.size() >= 3 && !bed.contains(Point(scaled<coord_t>(p.x()), scaled<coord_t>(p.y())))) || p.z() < 0. ||
            (height > 0. && p.z() > height))
            throw RuntimeError("The designed toolpath goes outside the printable area at " + coord_text(p) +
                               " (bed coordinates, mm). Make it smaller or lower.");
    }
    return moves;
}

// The start and end G-code variables a print sets, as far as they mean something without sliced objects.
void set_print_variables(PlaceholderParser &parser, const PrintConfig &config, const DynamicPrintConfig &full,
                         const std::vector<ToolpathMove> &moves, size_t layer_count)
{
    const int filament = 0;
    for (const char *key : { "initial_tool", "initial_extruder", "current_extruder", "initial_filament_id", "current_filament_id",
                             "initial_no_support_tool", "initial_no_support_extruder", "filament_extruder_id" })
        parser.set(key, filament);
    parser.set("first_tools", new ConfigOptionInts({ filament }));
    parser.set("first_filaments", new ConfigOptionInts({ filament }));
    // Sized as a sliced print sizes it.
    std::vector<unsigned char> used(std::max(size_t(MAXIMUM_EXTRUDER_NUMBER), config.filament_diameter.size()), 0);
    used.front() = 1;
    parser.set("is_extruder_used", new ConfigOptionBools(used));
    parser.set("num_extruders", int(config.nozzle_diameter.size()));
    parser.set("has_wipe_tower", false);
    parser.set("total_layer_count", int(layer_count));
    parser.set("layer_num", 0);
    parser.set("plate_name", std::string());
    parser.set("plate_number", std::string("1"));
    parser.set("model_name", std::string());
    parser.set("in_head_wrap_detect_zone", false);
    parser.set("is_all_bbl_filament", false);
    parser.set("has_tpu_in_first_layer", config.filament_type.get_at(filament) == "TPU");
    parser.set("z_offset", new ConfigOptionFloat(config.z_offset.value));
    parser.set("max_print_height", new ConfigOptionInt(int(config.printable_height.value)));
    parser.set("temperature", new ConfigOptionInts(config.nozzle_temperature));
    parser.set("first_layer_temperature", new ConfigOptionInts(config.nozzle_temperature_initial_layer));

    // Bed temperatures for the plate type in use.
    const BedType bed_type = config.curr_bed_type.value;
    const auto   *first_bed = full.option<ConfigOptionInts>(get_bed_temp_1st_layer_key(bed_type));
    const auto   *bed       = full.option<ConfigOptionInts>(get_bed_temp_key(bed_type));
    const int     first_bed_temp = first_bed != nullptr ? first_bed->get_at(filament) : 0;
    parser.set("bed_temperature_initial_layer", new ConfigOptionInts({ first_bed_temp }));
    parser.set("first_layer_bed_temperature", new ConfigOptionInts({ first_bed_temp }));
    parser.set("bed_temperature", new ConfigOptionInts({ bed != nullptr ? bed->get_at(filament) : first_bed_temp }));
    parser.set("bed_temperature_initial_layer_single", new ConfigOptionInt(first_bed_temp));
    parser.set("bed_temperature_initial_layer_vector", new ConfigOptionString());
    parser.set("chamber_temperature", new ConfigOptionInts(config.chamber_temperature));
    parser.set("overall_chamber_temperature", new ConfigOptionInt(config.chamber_temperature.get_at(filament)));

    // The bed and what the first layer covers: the plastic laid at the lowest height the path extrudes at.
    const BoundingBoxf bed_box(config.printable_area.values);
    parser.set("print_bed_min", new ConfigOptionFloats({ bed_box.min.x(), bed_box.min.y() }));
    parser.set("print_bed_max", new ConfigOptionFloats({ bed_box.max.x(), bed_box.max.y() }));
    parser.set("print_bed_size", new ConfigOptionFloats({ bed_box.size().x(), bed_box.size().y() }));
    double lowest = std::numeric_limits<double>::max();
    double top    = 0.;
    for (const ToolpathMove &move : moves)
        if (move.extrudes) {
            lowest = std::min(lowest, move.position.z());
            top    = std::max(top, move.position.z());
        }
    Points first_layer;
    for (size_t i = 0; i < moves.size(); ++i)
        if (moves[i].extrudes && moves[i].position.z() <= lowest + EPSILON) {
            for (const Vec3d &p : { moves[i - 1].position, moves[i].position })
                first_layer.emplace_back(scaled<coord_t>(p.x()), scaled<coord_t>(p.y()));
        }
    const Polygon hull = Geometry::convex_hull(first_layer);
    auto          hull_points = std::make_unique<ConfigOptionPoints>();
    for (const Point &p : hull.points)
        hull_points->values.emplace_back(unscaled(p));
    const BoundingBoxf box(hull_points->values);
    parser.set("first_layer_print_convex_hull", hull_points.release());
    parser.set("first_layer_print_min", new ConfigOptionFloats({ box.min.x(), box.min.y() }));
    parser.set("first_layer_print_max", new ConfigOptionFloats({ box.max.x(), box.max.y() }));
    parser.set("first_layer_print_size", new ConfigOptionFloats({ box.size().x(), box.size().y() }));
    parser.set("first_layer_center_no_wipe_tower", new ConfigOptionFloats({ box.center().x(), box.center().y() }));
    parser.set("max_print_z", new ConfigOptionInt(int(std::ceil(top))));
    parser.set("max_layer_z", new ConfigOptionFloat(top));
    parser.set("layer_z", new ConfigOptionFloat(lowest));
    if (const auto *first_height = full.option<ConfigOptionFloat>("initial_layer_print_height"))
        parser.set("first_layer_height", new ConfigOptionFloat(first_height->value));

    // Adaptive bed mesh over the first layer, as for a sliced print.
    BoundingBoxf mesh(config.bed_mesh_min.value, config.bed_mesh_max.value);
    const double margin = config.adaptive_bed_mesh_margin.value;
    mesh.min            = mesh.min.cwiseMax((box.min.array() - margin).matrix());
    mesh.max            = mesh.max.cwiseMin((box.max.array() + margin).matrix());
    parser.set("adaptive_bed_mesh_min", new ConfigOptionFloats({ mesh.min.x(), mesh.min.y() }));
    parser.set("adaptive_bed_mesh_max", new ConfigOptionFloats({ mesh.max.x(), mesh.max.y() }));
    int probe_x = std::max(3, int(std::ceil(mesh.size().x() / std::max(1., config.bed_mesh_probe_distance.value.x()))) + 1);
    int probe_y = std::max(3, int(std::ceil(mesh.size().y() / std::max(1., config.bed_mesh_probe_distance.value.y()))) + 1);
    std::string algo = "bicubic";
    if (probe_x * probe_y <= 6)
        algo = "lagrange";
    else if (config.gcode_flavor == gcfKlipper) {
        probe_x = std::max(probe_x, 4);
        probe_y = std::max(probe_y, 4);
    }
    parser.set("bed_mesh_probe_count", new ConfigOptionInts({ probe_x, probe_y }));
    parser.set("bed_mesh_algo", algo);
    PlaceholderParser::update_timestamp(parser.config_writable());
}

std::string process(const PlaceholderParser &parser, const std::string &what, const std::string &templ)
{
    try {
        return parser.process(templ, 0);
    } catch (const PlaceholderParserError &e) {
        throw PlaceholderParserError(what + " could not be filled in for the designed toolpath: " + e.what());
    }
}

void append_line(std::string &out, const std::string &line)
{
    if (line.empty())
        return;
    out += line;
    if (out.back() != '\n')
        out += '\n';
}

} // namespace

DesignedGCode designed_toolpath_gcode(const DesignedToolpath &path, const DynamicPrintConfig &full)
{
    PrintConfig config;
    config.apply(full, true);

    DesignedGCode out;
    Transform2d placement = Transform2d::Identity();
    if (path.placement)
        placement = *path.placement;
    else if (const BoundingBoxf bed_box(config.printable_area.values); bed_box.defined)
        placement.translate(bed_box.center());
    out.origin = placement * Vec2d::Zero();

    const std::vector<ToolpathMove> moves = placed_moves(path, config, placement);
    out.stats = toolpath_stats(moves);
    const PrintheadProfile head = PrintheadProfile::from_config(config);
    out.head_known = !head.empty();
    ToolpathClearanceSettings check;
    check.stitch_radius = path.stitch_radius;
    check.stitch_depth  = path.stitch_depth;
    out.clearance       = check_toolpath_clearance(moves, head, check);

    const size_t layer_count = size_t(std::count_if(path.steps.begin(), path.steps.end(),
                                                    [](const DesignedStep &s) { return s.type == DesignedStep::Type::Layer; }));
    PlaceholderParser parser(&full);
    set_print_variables(parser, config, full, moves, std::max<size_t>(1, layer_count));

    GCodeWriter writer;
    writer.apply_print_config(config);
    writer.set_extruders({ 0 });
    writer.init_extruder(0);
    const Extruder *filament = writer.filament();

    std::string &g = out.gcode;
    g += "; Designed toolpath: " + (path.name.empty() ? std::string("unnamed") : path.name) + "\n";
    g += "; made by Forca from the design's path, not by slicing a model\n";

    const std::string start = process(parser, "Machine start G-code", config.machine_start_gcode.value);
    int               temp_by_gcode = -1;
    const bool        start_sets_bed    = custom_gcode_sets_temperature(start, 140, 190, false, temp_by_gcode);
    const bool        start_sets_nozzle = custom_gcode_sets_temperature(start, 104, 109, config.gcode_flavor == gcfRepRapFirmware, temp_by_gcode);
    // As for a sliced print: Klipper's start macros heat the printer themselves.
    const bool emit_temperatures = config.gcode_flavor != gcfKlipper;
    const int  first_temp        = config.nozzle_temperature_initial_layer.get_at(0);
    if (emit_temperatures && !start_sets_bed) {
        const auto *bed_temp = parser.option("bed_temperature_initial_layer_single");
        if (const auto *t = dynamic_cast<const ConfigOptionInt *>(bed_temp); t != nullptr && t->value > 0)
            g += writer.set_bed_temperature(t->value, true);
    }
    if (emit_temperatures && !start_sets_nozzle && first_temp > 0)
        g += writer.set_temperature(first_temp, false);
    g += ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Role) + ExtrusionEntity::role_to_string(erCustom) + "\n";
    append_line(g, start);
    append_line(g, process(parser, "Filament start G-code", config.filament_start_gcode.get_at(0)));
    g += writer.preamble();
    if (emit_temperatures && !start_sets_nozzle && first_temp > 0)
        g += writer.set_temperature(first_temp, true);

    // The path.
    const double max_z_speed = path.max_z_speed > 0. ? path.max_z_speed :
                               !config.machine_max_speed_z.values.empty() ? config.machine_max_speed_z.values.front() : 0.;
    const double travel_speed = config.travel_speed.get_at(0);
    const double z_offset     = config.z_offset.value;
    ExtrusionRole role         = erNone;
    double        width        = -1.;
    double        current_f    = -1.;
    Vec3d         prev         = Vec3d::Zero();
    bool          started      = false;
    size_t        layer        = 0;
    double        layer_z      = 0.;
    auto          set_speed    = [&](double mm_s) {
        const double f = std::round(mm_s * 60.);
        if (std::abs(f - current_f) > EPSILON) {
            g += writer.set_speed(f);
            current_f = f;
        }
    };
    for (const DesignedStep &step : path.steps) {
        switch (step.type) {
        case DesignedStep::Type::Move: {
            const Vec3d to      = on_bed(step, placement);
            const Vec3d machine = to + Vec3d(0., 0., z_offset);
            const bool  extrude = step.volume > 0.;
            if (!started) {
                // From wherever the start G-code left the nozzle: up clear of the first point, over it, down onto it.
                const double clear_z = machine.z() + 2.;
                g += writer.travel_to_z(clear_z);
                set_speed(travel_speed);
                g += writer.extrude_to_xyz(Vec3d(machine.x(), machine.y(), clear_z), 0., std::string(), true);
                set_speed(std::min(travel_speed, max_z_speed > 0. ? max_z_speed : travel_speed));
                g += writer.extrude_to_xyz(machine, 0., std::string(), true);
                started = true;
                prev    = to;
                break;
            }
            if (extrude && step.role != role) {
                role = step.role;
                g += ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Role) + ExtrusionEntity::role_to_string(role) + "\n";
            }
            if (extrude && step.width > 0. && std::abs(step.width - width) > EPSILON) {
                width = step.width;
                g += ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Width) + fmt_g("%g", width) + "\n";
            }
            const double speed = step.speed > 0. ? step.speed : travel_speed;
            set_speed(limit_feedrate_by_z(prev, to, speed, max_z_speed));
            g += writer.extrude_to_xyz(machine, extrude ? filament->e_per_mm(step.volume) : 0., std::string(), !extrude);
            prev = to;
            break;
        }
        case DesignedStep::Type::Dwell:
            if (step.value > 0.)
                g += "G4 P" + std::to_string(int(std::lround(step.value * 1000.))) + "\n";
            break;
        case DesignedStep::Type::Fan:
            g += writer.set_fan(unsigned(std::lround(std::clamp(step.value, 0., 1.) * 100.)));
            break;
        case DesignedStep::Type::Temperature: {
            const double temp = step.relative ? config.nozzle_temperature.get_at(0) + step.value : step.value;
            g += writer.set_temperature(unsigned(std::lround(std::max(0., temp))), step.wait);
            break;
        }
        case DesignedStep::Type::Retract:
            g += writer.retract(false, step.value);
            break;
        case DesignedStep::Type::Unretract:
            g += writer.unretract();
            break;
        case DesignedStep::Type::Layer: {
            ++layer;
            layer_z = started ? prev.z() : layer_z;
            g += ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Layer_Change) + "\n";
            g += fmt_g(GCodeProcessor::s_IsBBLPrinter ? "; Z_HEIGHT: %g\n" : ";Z:%g\n", layer_z + step.value);
            g += ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Height) + fmt_g("%g", step.value) + "\n";
            break;
        }
        case DesignedStep::Type::Comment:
            g += "; " + step.text + "\n";
            break;
        }
    }

    g += ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Role) + ExtrusionEntity::role_to_string(erCustom) + "\n";
    parser.set("layer_num", int(layer));
    parser.set("layer_z", new ConfigOptionFloat(prev.z()));
    append_line(g, process(parser, "Filament end G-code", config.filament_end_gcode.get_at(0)));
    append_line(g, process(parser, "Machine end G-code", config.machine_end_gcode.value));
    g += writer.postamble();
    if (const auto *md5 = full.option<ConfigOptionBool>("gcode_md5_header"); md5 != nullptr && md5->value)
        g = gcode_md5_header(g) + "\n" + g;
    return out;
}

DesignedGCode export_designed_toolpath(const DesignedToolpath &path, const DynamicPrintConfig &config,
                                       const std::string &out_path, bool allow_hits)
{
    DesignedGCode out = designed_toolpath_gcode(path, config);
    if (!out.clearance.clear() && !allow_hits) {
        const ToolpathHit &hit = out.clearance.hits.front();
        throw RuntimeError("The printhead would hit printed plastic on " + std::to_string(out.clearance.hit_moves) +
                           " moves of the designed toolpath, first at " + coord_text(hit.nozzle) + " (bed coordinates, mm), " +
                           fmt_g("%.2f", hit.overlap) + " mm into the plastic. Change the design, or export anyway.");
    }
    {
        boost::nowide::ofstream file(out_path, std::ios::binary | std::ios::trunc);
        if (!file)
            throw RuntimeError("Cannot write the designed toolpath to " + out_path);
        file.write(out.gcode.data(), std::streamsize(out.gcode.size()));
        file.close();
        if (!file)
            throw RuntimeError("Failed writing the designed toolpath to " + out_path);
    }
    return out;
}

std::string DesignedToolpathRecipe::to_json() const
{
    nlohmann::ordered_json values_json = nlohmann::ordered_json::object();
    for (const auto &[name, value] : values)
        values_json[name] = value;
    return nlohmann::ordered_json{ { "template", template_id }, { "values", values_json } }.dump();
}

std::optional<DesignedToolpathRecipe> DesignedToolpathRecipe::from_json(const std::string &text)
{
    if (text.empty())
        return std::nullopt;
    try {
        const nlohmann::ordered_json j = nlohmann::ordered_json::parse(text);
        if (!j.is_object() || !j.contains("template") || !j["template"].is_string())
            return std::nullopt;
        DesignedToolpathRecipe recipe;
        recipe.template_id = j["template"].get<std::string>();
        if (j.contains("values") && j["values"].is_object())
            for (const auto &[name, value] : j["values"].items())
                if (value.is_number())
                    recipe.values.emplace_back(name, value.get<double>());
        return recipe;
    } catch (const std::exception &) {
        return std::nullopt;
    }
}

TriangleMesh designed_toolpath_outline(const DesignedToolpath &path)
{
    // The plastic's positions, in the design's coordinates.
    std::vector<Vec3d> points;
    Vec3d              prev = Vec3d::Zero();
    for (const DesignedStep &step : path.steps)
        if (step.type == DesignedStep::Type::Move) {
            if (step.volume > 0.) {
                points.push_back(prev);
                points.push_back(step.position);
            }
            prev = step.position;
        }
    double top = 0.;
    for (const Vec3d &p : points)
        top = std::max(top, p.z());
    if (points.empty() || top <= 0.)
        return {};

    // One ring per height band, about 1 mm apart: the convex outline of the band's points, sampled at fixed angles
    // around its centre so neighbouring rings join face to face.
    constexpr size_t SIDES = 72;
    const size_t     bands = std::clamp<size_t>(size_t(std::ceil(top)), 2, 400);
    std::vector<Points> band_points(bands + 1);
    for (const Vec3d &p : points) {
        const size_t band = std::min(bands, size_t(std::lround(p.z() / top * double(bands))));
        band_points[band].emplace_back(scaled<coord_t>(p.x()), scaled<coord_t>(p.y()));
    }
    struct Ring
    {
        Vec2d               centre = Vec2d::Zero();
        std::vector<double> radius;
    };
    std::vector<std::optional<Ring>> rings(bands + 1);
    for (size_t band = 0; band <= bands; ++band) {
        if (band_points[band].empty())
            continue;
        const Polygon hull = Geometry::convex_hull(band_points[band]);
        Ring          ring;
        for (const Point &p : hull.points)
            ring.centre += unscaled(p);
        ring.centre /= double(std::max<size_t>(1, hull.size()));
        ring.radius.assign(SIDES, 0.5); // a ring never shrinks below a thin strand
        for (size_t side = 0; side < SIDES; ++side) {
            const double angle = 2. * PI * double(side) / double(SIDES);
            const Vec2d  dir(std::cos(angle), std::sin(angle));
            // Where the ray from the centre leaves the hull.
            for (size_t i = 0; i < hull.size(); ++i) {
                const Vec2d  a = unscaled(hull.points[i]) - ring.centre;
                const Vec2d  b = unscaled(hull.points[(i + 1) % hull.size()]) - ring.centre;
                const Vec2d  e = b - a;
                const double den = dir.x() * e.y() - dir.y() * e.x();
                if (std::abs(den) < EPSILON)
                    continue;
                const double t = (a.x() * e.y() - a.y() * e.x()) / den;  // along the ray
                const double u = (a.x() * dir.y() - a.y() * dir.x()) / den; // along the edge
                if (t > 0. && u >= -EPSILON && u <= 1. + EPSILON)
                    ring.radius[side] = std::max(ring.radius[side], t);
            }
        }
        rings[band] = std::move(ring);
    }
    // Bands without plastic take the nearest ring below them, or above for the bottom ones.
    for (size_t band = 1; band <= bands; ++band)
        if (!rings[band])
            rings[band] = rings[band - 1];
    for (size_t band = bands; band-- > 0;)
        if (!rings[band])
            rings[band] = rings[band + 1];

    indexed_triangle_set its;
    for (size_t band = 0; band <= bands; ++band) {
        const double z = top * double(band) / double(bands);
        for (size_t side = 0; side < SIDES; ++side) {
            const double angle = 2. * PI * double(side) / double(SIDES);
            const Vec2d  p     = rings[band]->centre + rings[band]->radius[side] * Vec2d(std::cos(angle), std::sin(angle));
            its.vertices.emplace_back(float(p.x()), float(p.y()), float(z));
        }
    }
    const auto vertex = [](size_t band, size_t side) { return int(band * SIDES + side % SIDES); };
    for (size_t band = 0; band < bands; ++band)
        for (size_t side = 0; side < SIDES; ++side) {
            its.indices.emplace_back(vertex(band, side), vertex(band, side + 1), vertex(band + 1, side + 1));
            its.indices.emplace_back(vertex(band, side), vertex(band + 1, side + 1), vertex(band + 1, side));
        }
    const int bottom = int(its.vertices.size());
    its.vertices.emplace_back(rings.front()->centre.cast<float>().x(), rings.front()->centre.cast<float>().y(), 0.f);
    const int top_centre = int(its.vertices.size());
    its.vertices.emplace_back(rings.back()->centre.cast<float>().x(), rings.back()->centre.cast<float>().y(), float(top));
    for (size_t side = 0; side < SIDES; ++side) {
        its.indices.emplace_back(bottom, vertex(0, side + 1), vertex(0, side));
        its.indices.emplace_back(top_centre, vertex(bands, side), vertex(bands, side + 1));
    }
    return TriangleMesh(std::move(its));
}

} // namespace Slic3r
