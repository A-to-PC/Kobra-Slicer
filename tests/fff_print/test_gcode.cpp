#include <catch2/catch_all.hpp>

#include <memory>
#include <sstream>

#include "libslic3r/GCode.hpp"

using namespace Slic3r;

SCENARIO("Origin manipulation", "[GCode]") {
	Slic3r::GCode gcodegen;
	WHEN("set_origin to (10,0)") {
    	gcodegen.set_origin(Vec2d(10,0));
    	REQUIRE(gcodegen.origin() == Vec2d(10, 0));
    }
	WHEN("set_origin to (10,0) and translate by (5, 5)") {
		gcodegen.set_origin(Vec2d(10,0));
		gcodegen.set_origin(gcodegen.origin() + Vec2d(5, 5));
		THEN("origin returns reference to point") {
    		REQUIRE(gcodegen.origin() == Vec2d(15,5));
    	}
    }
}

#include "libslic3r/GCodeReader.hpp"
#include "libslic3r/ModelArrange.hpp"
#include "libslic3r/Preset.hpp"
#include "test_data.hpp"
#include <boost/algorithm/string/predicate.hpp>
#include <boost/nowide/fstream.hpp>

namespace {
// Per toolchange: filament pulled back between the last extrusion and the T command, and
// filament pushed back after it before the next extrusion. Relative E only.
struct ToolchangeE { double pulled = 0.; double primed = 0.; };
std::vector<ToolchangeE> toolchange_e(const std::string &gcode)
{
    std::vector<ToolchangeE> out;
    double pulled = 0., primed = 0.;
    bool   extruded_yet = false, after_tc = false;
    GCodeReader parser;
    parser.parse_buffer(gcode, [&](GCodeReader &self, const GCodeReader::GCodeLine &line) {
        if (boost::starts_with(line.cmd(), "T") && line.cmd().size() > 1 && isdigit(line.cmd()[1])) {
            if (extruded_yet) {
                out.push_back({pulled, 0.});
                after_tc = true;
            }
            primed = 0.;
            return;
        }
        if (line.cmd() != "G1" || !line.has(Slic3r::Axis::E))
            return;
        const double e  = line.value(Slic3r::Axis::E);
        const bool   xy = line.has(Slic3r::Axis::X) || line.has(Slic3r::Axis::Y);
        if (e > 0. && xy) { // an extrusion
            if (after_tc) { out.back().primed = primed; after_tc = false; }
            extruded_yet = true;
            pulled = 0.;
            primed = 0.;
        } else if (e < 0.) {
            pulled += -e;
        } else if (after_tc) {
            primed += e;
        }
    });
    return out;
}

// A two-filament config the way the app builds one: PresetBundle::full_fff_config merges one
// filament preset per slot, so every filament setting, every per-extruder setting and the
// project's colours and flush matrix all have two entries. set_num_filaments() alone only
// resizes the retraction keys; tool ordering then reads filament_colour[1] off the end of a
// one-entry vector (ToolOrdering.cpp, get_recommended_filament_maps) and the slice crashes.
void two_filaments(DynamicPrintConfig &config)
{
    config.set_num_extruders(2);
    config.set_num_filaments(2);
    const auto &defaults = FullPrintConfig::defaults();
    for (const std::string &key : Preset::filament_options()) {
        ConfigOption *opt = config.option(key, false);
        if (opt != nullptr && opt->is_vector() && static_cast<ConfigOptionVectorBase*>(opt)->size() == 1)
            static_cast<ConfigOptionVectorBase*>(opt)->resize(2, defaults.option(key));
    }
    config.option<ConfigOptionStrings>("filament_colour", true)->values      = { "#FFFFFF", "#000000" };
    config.option<ConfigOptionFloats>("flush_volumes_matrix", true)->values  = { 0., 100., 100., 0. };
    config.option<ConfigOptionFloats>("flush_volumes_vector", true)->values  = { 70., 70., 70., 70. };
    config.option<ConfigOptionInts>("filament_map", true)->values            = { 1, 1 };
    // Both filaments on the one head, as the toolchanger's own T commands expect; the automatic
    // grouping would otherwise be free to move filament 2.
    config.set_deserialize_strict({ { "filament_map_mode", "Manual" } });
}

// Slic3r::Test::slice(), plus the one thing the app always sets and the test helper does not:
// whether the printer is a Bambu one. Print::m_isBBLPrinter has no initialiser, so left alone it
// is whatever the memory held, and a Bambu slice writes "M1020 S1" instead of "T1". The app sets
// it from the preset vendor (BackgroundSlicingProcess), false for Flashforge.
std::string slice_non_bbl(const DynamicPrintConfig &config_in)
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.apply(config_in);
    Model model;
    ModelObject *object = model.add_object();
    object->name = "cube.stl";
    object->add_volume(Slic3r::Test::mesh(Slic3r::Test::TestMesh::cube_20x20x20));
    object->add_instance();
    arrange_objects(model, InfiniteBed{}, ArrangeParams{ scaled(min_object_distance(config)) });
    object->ensure_on_bed();
    Print print;
    print.is_BBL_printer() = false;
    print.auto_assign_extruders(object);
    print.apply(model, config);
    // Twice, as the app does on every change: the first apply runs before the regions exist, sees
    // one used filament and switches the prime tower off (normalize_fdm_2); the second sees both.
    print.apply(model, config);
    print.validate();
    print.set_status_silent();
    return Slic3r::Test::gcode(print);
}
} // namespace

// Jason, 19/12/2026: "tower on, stock setting, tower off, my extruder prime settings".
// Tower off: park 3 mm, prime = Prime after pickup when set, else 3. The tower-on boxes (toolchange
// Length / Extra length on restart) are never read with the tower off, so changing them for one mode
// can never move the other.
static DynamicPrintConfig toolchange_test_config(bool tower)
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    two_filaments(config);
    config.set_deserialize_strict({
        { "gcode_flavor",                     "klipper" },
        { "nozzle_diameter",                  "0.4,0.4" },
        { "filament_diameter",                "1.75,1.75" },
        { "sparse_infill_filament_id",        2 },
        { "sparse_infill_density",            "20%" },
        { "use_relative_e_distances",         true },
        { "retraction_length",                "0.8,0.8" },
        { "retract_restart_extra",            "0,0" },
        { "retract_length_toolchange",        "3,3" },
        { "retract_restart_extra_toolchange", "-0.8,-0.8" },
        { "wipe",                             "0,0" },
        { "z_hop",                            "0,0" },
        { "enable_prime_tower",               tower },
        { "single_extruder_multi_material",   false }, // the C5: a nozzle per head, as in Jason's files
    });
    return config;
}

TEST_CASE("Tower off: park 3 mm, prime is Prime after pickup or 3, the tower-on boxes are not read", "[GCode][Toolchange]")
{
    DynamicPrintConfig config = toolchange_test_config(false);

    SECTION("Prime after pickup 0: 3 out, 3 back") {
        config.set_deserialize_strict({ { "toolchange_prime_length", "0,0" } });
        const auto changes = toolchange_e(slice_non_bbl(config));
        REQUIRE(changes.size() > 5);
        for (const ToolchangeE &c : changes) {
            CHECK(c.pulled == Catch::Approx(3.0).margin(1e-4));
            CHECK(c.primed == Catch::Approx(3.0).margin(1e-4));
        }
    }
    SECTION("Prime after pickup set: 3 out, that prime back (the whole prime, not extra on top)") {
        config.set_deserialize_strict({ { "toolchange_prime_length", "2,2" } });
        const auto changes = toolchange_e(slice_non_bbl(config));
        REQUIRE(changes.size() > 5);
        for (const ToolchangeE &c : changes) {
            CHECK(c.pulled == Catch::Approx(3.0).margin(1e-4));
            CHECK(c.primed == Catch::Approx(2.0).margin(1e-4));
        }
    }
    SECTION("Tower-on boxes changed (Length 0.8, Extra 0, or Length 0): tower off is the same") {
        for (const char *length : { "0.8,0.8", "0,0", "5,5" }) {
            config.set_deserialize_strict({ { "retract_length_toolchange", length },
                                            { "retract_restart_extra_toolchange", "0,0" },
                                            { "toolchange_prime_length", "0,0" } });
            const auto changes = toolchange_e(slice_non_bbl(config));
            REQUIRE(changes.size() > 5);
            for (const ToolchangeE &c : changes) {
                CHECK(c.pulled == Catch::Approx(3.0).margin(1e-4));
                CHECK(c.primed == Catch::Approx(3.0).margin(1e-4));
            }
        }
    }
}

// Every line but the settings block the slicer writes at the end of the file.
static std::string moves_only(const std::string &gcode)
{
    std::string out;
    size_t pos = 0;
    while (pos < gcode.size()) {
        size_t nl = gcode.find('\n', pos);
        if (nl == std::string::npos) nl = gcode.size();
        const std::string line = gcode.substr(pos, nl - pos);
        if (!boost::starts_with(line, "; "))
            out += line + "\n";
        pos = nl + 1;
    }
    return out;
}

TEST_CASE("Tower on: stock toolchange retraction, the tower-off prime is not used", "[GCode][Toolchange]")
{
    DynamicPrintConfig config = toolchange_test_config(true);
    config.set_deserialize_strict({ { "toolchange_prime_length", "0,0" } });
    const std::string stock = slice_non_bbl(config);
    REQUIRE(stock.find("; enable_prime_tower = 1") != std::string::npos); // the tower really is on
    REQUIRE(moves_only(stock).find(";TYPE:Prime tower") != std::string::npos);
    const auto changes = toolchange_e(stock);
    REQUIRE(changes.size() > 5);
    for (const ToolchangeE &c : changes)
        CHECK(c.pulled == Catch::Approx(3.0).margin(1e-4)); // the toolchange Length, as stock
    config.set_deserialize_strict({ { "toolchange_prime_length", "2,2" } });
    const std::string primed = slice_non_bbl(config);
    const bool same = moves_only(primed) == moves_only(stock);
    if (!same) { // keep both for a diff
        boost::nowide::ofstream("tower_on_prime0.gcode") << stock;
        boost::nowide::ofstream("tower_on_prime2.gcode") << primed;
    }
    CHECK(same);
}


// Jason, 20/12/2026: unticking "Independent support layer height" and reslicing in the same
// session wrote every support line as tiny straight G1 pieces (no arcs, nothing simplified):
// 5.1 M support moves vs 0.44 M, a 225 MB file. A fresh slice of the same settings was normal.
namespace {
struct SupportMoves { size_t lines = 0; size_t arcs = 0; };
SupportMoves support_moves(const std::string &gcode)
{
    SupportMoves out;
    bool in_support = false;
    std::istringstream in(gcode);
    for (std::string line; std::getline(in, line);) {
        if (boost::starts_with(line, ";TYPE:"))
            in_support = boost::starts_with(line, ";TYPE:Support");
        else if (in_support && (boost::starts_with(line, "G2 ") || boost::starts_with(line, "G3 ")))
            ++out.arcs;
        else if (in_support && boost::starts_with(line, "G1 "))
            ++out.lines;
    }
    return out;
}
DynamicPrintConfig support_test_config(bool independent)
{
    DynamicPrintConfig config = DynamicPrintConfig::full_print_config();
    config.set_deserialize_strict({
        { "gcode_flavor",                     "klipper" },
        { "enable_support",                   true },
        { "support_type",                     "tree(auto)" },
        { "support_style",                    "tree_slim" },
        { "enable_arc_fitting",               true },
        { "enable_prime_tower",               false },
        { "independent_support_layer_height", independent },
        { "support_top_z_distance",           0.3 },
        { "layer_height",                     0.2 },
    });
    return config;
}
}

TEST_CASE("Support is simplified again when Independent support layer height changes", "[GCode][Support]")
{
    Model model;
    ModelObject *object = model.add_object();
    object->name = "overhang.stl";
    object->add_volume(Slic3r::Test::mesh(Slic3r::Test::TestMesh::overhang));
    object->add_instance();
    arrange_objects(model, InfiniteBed{}, ArrangeParams{ scaled(10.) });
    object->ensure_on_bed();

    auto slice = [&model](Print &print, const DynamicPrintConfig &config) {
        print.is_BBL_printer() = false;
        print.apply(model, config);
        print.apply(model, config);
        print.validate();
        return Slic3r::Test::gcode(print);
    };

    Print fresh;
    const SupportMoves want = support_moves(slice(fresh, support_test_config(false)));
    REQUIRE(want.arcs > 0);

    Print session; // the app keeps one Print and re-applies the changed config
    slice(session, support_test_config(true));
    const SupportMoves got = support_moves(slice(session, support_test_config(false)));
    INFO("fresh: " << want.lines << " lines, " << want.arcs << " arcs; reslice: " << got.lines << " lines, " << got.arcs << " arcs");
    CHECK(got.arcs == want.arcs);
    CHECK(got.lines == want.lines);
}


// Jason's actual order on 20/12: tower off (independent on), tower on (the app forces independent
// off), then tower off with independent unticked. Only the last file was broken.
TEST_CASE("Support stays simplified through tower off, on, off", "[GCode][Support]")
{
    Model model;
    ModelObject *object = model.add_object();
    object->name = "overhang.stl";
    object->add_volume(Slic3r::Test::mesh(Slic3r::Test::TestMesh::overhang));
    object->add_instance();
    arrange_objects(model, InfiniteBed{}, ArrangeParams{ scaled(10.) });
    object->ensure_on_bed();

    auto config_for = [](bool tower, bool independent) {
        DynamicPrintConfig config = support_test_config(independent);
        two_filaments(config);
        config.set_deserialize_strict({
            { "nozzle_diameter",                "0.4,0.4" },
            { "filament_diameter",              "1.75,1.75" },
            { "sparse_infill_filament_id",      2 },
            { "sparse_infill_density",          "20%" },
            { "single_extruder_multi_material", false },
            { "enable_prime_tower",             tower },
        });
        return config;
    };
    auto slice = [&model](Print &print, const DynamicPrintConfig &config) {
        print.is_BBL_printer() = false;
        print.auto_assign_extruders(model.objects.front());
        print.apply(model, config);
        print.apply(model, config);
        print.validate();
        return Slic3r::Test::gcode(print);
    };

    Print fresh;
    const SupportMoves want = support_moves(slice(fresh, config_for(false, false)));
    REQUIRE(want.arcs > 0);

    Print session;
    slice(session, config_for(false, true));
    slice(session, config_for(true, true));
    const SupportMoves got = support_moves(slice(session, config_for(false, false)));
    INFO("fresh: " << want.lines << " lines, " << want.arcs << " arcs; session: " << got.lines << " lines, " << got.arcs << " arcs");
    CHECK(got.arcs == want.arcs);
    CHECK(got.lines == want.lines);
}
