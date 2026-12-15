#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "libslic3r/Exception.hpp"
#include "libslic3r/GCode/DesignedToolpath.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include "libslic3r/GCode/Md5Header.hpp"
#include "libslic3r/GCodeReader.hpp"
#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/ExtrusionEntity.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintBase.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/libslic3r.h"

#include "test_helpers.hpp"
#include "test_utils.hpp"

#include <boost/filesystem/operations.hpp>
#include <boost/nowide/fstream.hpp>

#include <cmath>
#include <cstddef>
#include <ios>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace Slic3r;
using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;
using Catch::Matchers::WithinAbs;

namespace {

constexpr double FLOW_RATIO = 0.95;
constexpr double Z_OFFSET   = 0.5;

DynamicPrintConfig printer()
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.set_deserialize_strict({
        { "gcode_flavor", "marlin2" },
        { "printable_area", "0x0,200x0,200x200,0x200" },
        { "printable_height", "200" },
        { "machine_start_gcode", "START_PRINT EXTRUDER_TEMP=[nozzle_temperature_initial_layer] BED_TEMP=[bed_temperature_initial_layer_single]" },
        { "machine_end_gcode", "END_PRINT" },
        { "nozzle_temperature_initial_layer", "240" },
        { "nozzle_temperature", "235" },
        { "filament_diameter", "1.75" },
        { "filament_flow_ratio", "0.95" },
        { "z_offset", "0.5" },
        { "use_relative_e_distances", "1" },
        { "travel_speed", "100" },
        { "layer_change_gcode", "G92 E0" },
    });
    return config;
}

DesignedStep travel(double x, double y, double z, double speed = 0.)
{
    DesignedStep s;
    s.position = Vec3d(x, y, z);
    s.speed    = speed;
    return s;
}

DesignedStep extrude(double x, double y, double z, double volume, double speed)
{
    DesignedStep s = travel(x, y, z, speed);
    s.volume       = volume;
    return s;
}

DesignedStep step(DesignedStep::Type type, double value = 0.)
{
    DesignedStep s;
    s.type  = type;
    s.value = value;
    return s;
}

// A 10 mm line on the first layer.
DesignedToolpath line()
{
    DesignedToolpath path;
    path.name  = "line";
    path.steps = { travel(0., 0., 0.2), extrude(10., 0., 0.2, 1., 10.) };
    return path;
}

struct Move
{
    double x = 0., y = 0., z = 0., e = 0., f = 0.;
};

// Every move of the G-code with its end position, E and the feed rate in effect.
std::vector<Move> moves(const std::string &gcode)
{
    std::vector<Move> out;
    GCodeReader       reader;
    double            f = 0.;
    reader.parse_buffer(gcode, [&](GCodeReader &r, const GCodeReader::GCodeLine &line) {
        if (line.has_f())
            f = line.f();
        if (line.cmd_is("G1") && (line.has_x() || line.has_y() || line.has_z()))
            out.push_back({ r.x() + line.dist_X(r), r.y() + line.dist_Y(r), r.z() + line.dist_Z(r), line.has_e() ? line.e() : 0., f });
    });
    return out;
}

size_t count(const std::string &text, const std::string &what)
{
    size_t n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
        ++n;
    return n;
}

} // namespace

TEST_CASE("A designed path is placed on the bed's centre with the filament's flow and the printer's Z offset", "[DesignedToolpath]")
{
    const DesignedGCode out = designed_toolpath_gcode(line(), printer());
    // The 200 x 200 bed's centre.
    CHECK_THAT(out.origin.x(), WithinAbs(100., 1e-9));
    CHECK_THAT(out.origin.y(), WithinAbs(100., 1e-9));
    const std::vector<Move> ms = moves(out.gcode);
    REQUIRE(!ms.empty());
    const Move &last = ms.back();
    CHECK_THAT(last.x, WithinAbs(110., 1e-3));
    CHECK_THAT(last.y, WithinAbs(100., 1e-3));
    CHECK_THAT(last.z, WithinAbs(0.2 + Z_OFFSET, 1e-3));
    // 1 mm^3 of plastic through 1.75 mm filament at the filament's flow ratio, at 10 mm/s.
    CHECK_THAT(last.e, WithinAbs(FLOW_RATIO / (PI * 0.875 * 0.875), 1e-4));
    CHECK_THAT(last.f, WithinAbs(600., 1e-9));
}

TEST_CASE("A designed path goes up clear of its first point before it moves over it", "[DesignedToolpath]")
{
    const std::vector<Move> ms = moves(designed_toolpath_gcode(line(), printer()).gcode);
    REQUIRE(ms.size() >= 3);
    // Up 2 mm above the first point, across to it, down onto it.
    CHECK_THAT(ms[0].z, WithinAbs(0.2 + Z_OFFSET + 2., 1e-3));
    CHECK_THAT(ms[1].x, WithinAbs(100., 1e-3));
    CHECK_THAT(ms[1].z, WithinAbs(0.2 + Z_OFFSET + 2., 1e-3));
    CHECK_THAT(ms[2].z, WithinAbs(0.2 + Z_OFFSET, 1e-3));
}

TEST_CASE("The printer's start and end G-code are filled in around a designed path", "[DesignedToolpath]")
{
    const std::string gcode = designed_toolpath_gcode(line(), printer()).gcode;
    CHECK_THAT(gcode, ContainsSubstring("START_PRINT EXTRUDER_TEMP=240 BED_TEMP="));
    CHECK(gcode.find("START_PRINT") < gcode.find("G1 X110"));
    CHECK(gcode.find("END_PRINT") > gcode.find("G1 X110"));
}

TEST_CASE("Temperatures are set for a designed path only when the start G-code does not set them", "[DesignedToolpath]")
{
    DynamicPrintConfig config = printer();
    // START_PRINT is a macro: Forca sets the nozzle temperature and waits for it.
    std::string gcode = designed_toolpath_gcode(line(), config).gcode;
    CHECK(count(gcode, "M104 S240") == 1);
    CHECK(count(gcode, "M109 S240") == 1);
    CHECK(gcode.find("M109 S240") > gcode.find("START_PRINT"));

    config.set_deserialize_strict({ { "machine_start_gcode", "M109 S[nozzle_temperature_initial_layer]" } });
    gcode = designed_toolpath_gcode(line(), config).gcode;
    CHECK(count(gcode, "M104") == 0);
    CHECK(count(gcode, "M109") == 1);
}

TEST_CASE("A design can set the nozzle relative to the filament's temperature", "[DesignedToolpath]")
{
    DesignedToolpath path = line();
    DesignedStep     cooler = step(DesignedStep::Type::Temperature, -20.);
    cooler.relative          = true;
    path.steps.push_back(cooler);
    path.steps.push_back(step(DesignedStep::Type::Temperature, 220.));
    const std::string gcode = designed_toolpath_gcode(path, printer()).gcode;
    // The filament prints at 235 C; 20 C below that, then 220 C as given.
    CHECK(count(gcode, "M104 S215") == 1);
    CHECK(count(gcode, "M104 S220") == 1);
}

TEST_CASE("A steep move of a designed path is slowed to the Z speed limit", "[DesignedToolpath]")
{
    DesignedToolpath path = line();
    // 5 mm long, 4 mm of it up: at 50 mm/s Z would move at 40 mm/s.
    path.steps.push_back(extrude(13., 0., 4.2, 1., 50.));
    path.max_z_speed = 8.;
    const std::vector<Move> ms = moves(designed_toolpath_gcode(path, printer()).gcode);
    REQUIRE(!ms.empty());
    // Capped at 8 mm/s of Z, the whole move runs at 10 mm/s.
    CHECK_THAT(ms.back().f, WithinAbs(600., 1e-9));
}

TEST_CASE("A designed path that leaves the printable area is refused", "[DesignedToolpath]")
{
    DesignedToolpath path = line();
    path.steps.push_back(extrude(150., 0., 0.2, 1., 10.)); // 250 mm on a 200 mm bed
    CHECK_THROWS_AS(designed_toolpath_gcode(path, printer()), Slic3r::RuntimeError);
}

TEST_CASE("A designed path must start with a travel and give every extrusion a speed", "[DesignedToolpath]")
{
    DesignedToolpath starts_extruding;
    starts_extruding.steps = { extrude(0., 0., 0.2, 1., 10.) };
    CHECK_THROWS_AS(designed_toolpath_gcode(starts_extruding, printer()), Slic3r::RuntimeError);
    DesignedToolpath no_speed = line();
    no_speed.steps.back().speed = 0.;
    CHECK_THROWS_AS(designed_toolpath_gcode(no_speed, printer()), Slic3r::RuntimeError);
}

TEST_CASE("Start G-code a designed path cannot fill in names the part that failed", "[DesignedToolpath]")
{
    DynamicPrintConfig config = printer();
    config.set_deserialize_strict({ { "machine_start_gcode", "M117 [no_such_variable]" } });
    try {
        designed_toolpath_gcode(line(), config);
        FAIL("the start G-code was filled in");
    } catch (const Slic3r::PlaceholderParserError &e) {
        CHECK_THAT(std::string(e.what()), ContainsSubstring("Machine start G-code"));
    }
}

TEST_CASE("Layer marks of a designed path reach the G-code preview", "[DesignedToolpath]")
{
    DesignedToolpath path = line();
    path.steps.insert(path.steps.begin() + 1, step(DesignedStep::Type::Layer, 0.2));
    const std::string gcode = designed_toolpath_gcode(path, printer()).gcode;
    CHECK(count(gcode, ";" + GCodeProcessor::reserved_tag(GCodeProcessor::ETags::Layer_Change)) == 1);
}

TEST_CASE("A designed path starts with the MD5 line when the printer wants one", "[DesignedToolpath]")
{
    DynamicPrintConfig config = printer();
    config.set_deserialize_strict({ { "gcode_md5_header", "1" } });
    const std::string gcode = designed_toolpath_gcode(line(), config).gcode;
    REQUIRE_THAT(gcode, StartsWith("; MD5:"));
    const size_t end_of_header = gcode.find('\n');
    CHECK(gcode.substr(0, end_of_header) == gcode_md5_header(gcode.substr(end_of_header + 1)));
    CHECK_THAT(designed_toolpath_gcode(line(), printer()).gcode, !StartsWith("; MD5:"));
}

TEST_CASE("A designed path the printhead would hit is written only when asked", "[DesignedToolpath]")
{
    DynamicPrintConfig config = printer();
    config.set_deserialize_strict({ { "printhead_outline", "0x0, 4.05x2, 4.05x11.5, 9.9x11.5" } });
    // A tooth: up 3 mm at 60 deg, then down at 40 deg, which brings the hex into the strand just printed.
    DesignedToolpath path;
    path.steps = { travel(0., 0., 0.2), extrude(3. / std::tan(PI / 3.), 0., 3.2, 1., 5.),
                   extrude(3. / std::tan(PI / 3.) + 3. / std::tan(40. * PI / 180.), 0., 0.2, 1., 5.) };
    const DesignedGCode out = designed_toolpath_gcode(path, config);
    CHECK(out.head_known);
    CHECK_FALSE(out.clearance.clear());

    ScopedTemporaryFile file(".gcode");
    CHECK_THROWS_AS(export_designed_toolpath(path, config, file.string()), Slic3r::RuntimeError);
    CHECK_FALSE(boost::filesystem::exists(file.path()));
    export_designed_toolpath(path, config, file.string(), true);
    boost::nowide::ifstream in(file.string(), std::ios::binary);
    const std::string       written((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(written == out.gcode);
}

namespace {

// A 10 mm radius tube printed as one spiral from 0.2 mm to 3.2 mm, one turn per 0.2 mm.
DesignedToolpath tube()
{
    DesignedToolpath path;
    path.name = "tube";
    path.steps.push_back(travel(10., 0., 0.2));
    const int per_turn = 60;
    for (int i = 1; i <= 15 * per_turn; ++i) {
        const double a = 2. * PI * double(i) / per_turn;
        path.steps.push_back(extrude(10. * std::cos(a), 10. * std::sin(a), 0.2 + 0.2 * double(i) / per_turn, 0.1, 10.));
    }
    return path;
}

Vec3d last_extrusion(const std::string &gcode)
{
    Vec3d out = Vec3d::Zero();
    for (const Move &m : moves(gcode))
        if (m.e > 0.)
            out = Vec3d(m.x, m.y, m.z);
    return out;
}

} // namespace

TEST_CASE("The outline of a designed path covers its plastic from the bed to its top", "[DesignedToolpath]")
{
    TriangleMesh        outline = designed_toolpath_outline(tube());
    const BoundingBoxf3 box     = outline.bounding_box();
    CHECK_THAT(box.min.z(), WithinAbs(0., 1e-6));
    CHECK_THAT(box.max.z(), WithinAbs(3.2, 1e-4));
    CHECK_THAT(box.min.x(), WithinAbs(-10., 0.05));
    CHECK_THAT(box.max.y(), WithinAbs(10., 0.05));
    // A closed, outward-facing cylinder: its volume is the tube's, give or take the sampled outline.
    CHECK_THAT(outline.volume(), WithinAbs(PI * 10. * 10. * 3.2, 0.03 * PI * 10. * 10. * 3.2));
    CHECK(designed_toolpath_outline(DesignedToolpath()).empty());
}

TEST_CASE("A designed toolpath's recipe survives its JSON form", "[DesignedToolpath]")
{
    DesignedToolpathRecipe recipe;
    recipe.template_id = "crown_vase";
    recipe.values      = { { "height", 60. }, { "lobes", 6. }, { "twist", -45.5 } };
    const std::optional<DesignedToolpathRecipe> back = DesignedToolpathRecipe::from_json(recipe.to_json());
    REQUIRE(back.has_value());
    CHECK(back->template_id == "crown_vase");
    CHECK(back->values == recipe.values);
    CHECK_FALSE(DesignedToolpathRecipe::from_json("").has_value());
    CHECK_FALSE(DesignedToolpathRecipe::from_json("not json").has_value());
    CHECK_FALSE(DesignedToolpathRecipe::from_json("{\"values\": {}}").has_value());
}

TEST_CASE("A placement turns and moves a designed path on the bed", "[DesignedToolpath]")
{
    DesignedToolpath path = line();
    Transform2d      placement = Transform2d::Identity();
    placement.translate(Vec2d(50., 60.));
    placement.rotate(PI / 2.);
    path.placement = placement;
    const Vec3d end = last_extrusion(designed_toolpath_gcode(path, printer()).gcode);
    // The 10 mm line along X now runs along Y from (50, 60).
    CHECK_THAT(end.x(), WithinAbs(50., 1e-3));
    CHECK_THAT(end.y(), WithinAbs(70., 1e-3));
}

namespace {

// A designed toolpath object made as the GUI makes one: its outline in the design's coordinates, one instance.
ModelObject *add_designed(Model &model, const DesignedToolpath &path, const Vec3d &offset)
{
    ModelObject *object = model.add_object();
    object->name        = path.name;
    object->add_volume(designed_toolpath_outline(path), ModelVolumeType::MODEL_PART, false);
    DesignedToolpathRecipe recipe;
    recipe.template_id          = "tube";
    object->forca_toolpath      = recipe.to_json();
    object->forca_toolpath_path = std::make_shared<const DesignedToolpath>(path);
    object->add_instance()->set_offset(offset);
    object->invalidate_bounding_box();
    return object;
}

} // namespace

TEST_CASE("A plate with a designed toolpath prints the path where its object stands", "[DesignedToolpath]")
{
    const DynamicPrintConfig config = printer();
    Model                    model;
    ModelObject             *object = add_designed(model, tube(), Vec3d(80., 90., 0.));
    Print                    print;
    print.auto_assign_extruders(object);
    print.apply(model, config);
    const StringObjectException valid = print.validate();
    INFO(valid.string);
    REQUIRE(valid.string.empty());
    const std::string out = Test::gcode(print);
    // The spiral ends at its start angle, 10 mm along X from where the object stands, at its top.
    const Vec3d end = last_extrusion(out);
    CHECK_THAT(end.x(), WithinAbs(90., 1e-2));
    CHECK_THAT(end.y(), WithinAbs(90., 1e-2));
    CHECK_THAT(end.z(), WithinAbs(3.2 + Z_OFFSET, 1e-2));
    // Nothing of the outline mesh is printed: no infill, no inner walls.
    CHECK(out.find(ExtrusionEntity::role_to_string(erInternalInfill)) == std::string::npos);
    CHECK(out.find(ExtrusionEntity::role_to_string(erPerimeter)) == std::string::npos);
}

TEST_CASE("A designed toolpath prints alone, and only moved and turned", "[DesignedToolpath]")
{
    const DynamicPrintConfig config = printer();
    {
        Model        model;
        ModelObject *designed = add_designed(model, tube(), Vec3d(60., 60., 0.));
        ModelObject *cube     = model.add_object();
        cube->add_volume(TriangleMesh(its_make_cube(10., 10., 10.)));
        cube->add_instance()->set_offset(Vec3d(140., 140., 0.));
        Print print;
        print.auto_assign_extruders(designed);
        print.auto_assign_extruders(cube);
        print.apply(model, config);
        CHECK_FALSE(print.validate().string.empty());
    }
    {
        Model        model;
        ModelObject *designed = add_designed(model, tube(), Vec3d(100., 100., 0.));
        designed->instances.front()->set_scaling_factor(Vec3d(1.5, 1.5, 1.5));
        Print print;
        print.auto_assign_extruders(designed);
        print.apply(model, config);
        CHECK_FALSE(print.validate().string.empty());
    }
}
