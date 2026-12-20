#include <catch2/catch_all.hpp>

#include "libslic3r/GCodeReader.hpp"
#include "libslic3r/Layer.hpp"

#include "test_data.hpp" // get access to init_print, etc

using namespace Slic3r::Test;
using namespace Slic3r;

TEST_CASE("SupportMaterial: Three raft layers created", "[SupportMaterial]")
{
	Slic3r::Print print;
	Slic3r::Test::init_and_process_print({ TestMesh::cube_20x20x20 }, print, {
        { "enable_support", 1 },
        { "raft_layers",    3 }
		});
    REQUIRE(print.objects().front()->support_layers().size() == 3);
}

TEST_CASE("SupportMaterial: enforced support layers are generated", "[SupportMaterial]")
{
    // enforce_support_layers forces support on the first N layers even with support off.
    Slic3r::Print baseline;
    Slic3r::Test::init_and_process_print({ TestMesh::overhang }, baseline, {
        { "enable_support",         0 },
        { "enforce_support_layers", 0 }
    });
    REQUIRE(baseline.objects().front()->support_layers().empty());

    Slic3r::Print enforced;
    Slic3r::Test::init_and_process_print({ TestMesh::overhang }, enforced, {
        { "enable_support",         0 },
        { "enforce_support_layers", 100 }
    });
    REQUIRE(enforced.objects().front()->support_layers().size() > 0);
}

SCENARIO("SupportMaterial: support_layers_z and contact_distance", "[SupportMaterial]")
{
    // Box h = 20mm, hole bottom at 5mm, hole height 10mm (top edge at 15mm).
    TriangleMesh mesh = Slic3r::Test::mesh(Slic3r::Test::TestMesh::cube_with_hole);
    mesh.rotate_x(float(M_PI / 2));

	auto check = [](Slic3r::Print &print, bool &first_support_layer_height_ok, bool &layer_height_minimum_ok, bool &layer_height_maximum_ok)
	{
        ConstSupportLayerPtrsAdaptor support_layers = print.objects().front()->support_layers();

		first_support_layer_height_ok = support_layers.front()->print_z == print.config().initial_layer_print_height.value;

		layer_height_minimum_ok = true;
		layer_height_maximum_ok = true;
		double min_layer_height = print.config().min_layer_height.values.front();
		double max_layer_height = print.config().nozzle_diameter.values.front();
		if (print.config().max_layer_height.values.front() > EPSILON)
			max_layer_height = std::min(max_layer_height, print.config().max_layer_height.values.front());
		for (size_t i = 1; i < support_layers.size(); ++ i) {
			if (support_layers[i]->print_z - support_layers[i - 1]->print_z < min_layer_height - EPSILON)
				layer_height_minimum_ok = false;
			if (support_layers[i]->print_z - support_layers[i - 1]->print_z > max_layer_height + EPSILON)
				layer_height_maximum_ok = false;
		}
	};

    GIVEN("A print object having one modelObject") {
        WHEN("Layer height = 0.2 and first layer height = 0.4") {
			Slic3r::Print print;
			Slic3r::Test::init_and_process_print({ mesh }, print, {
                { "enable_support",             1 },
                { "layer_height",               0.2 },
                { "initial_layer_print_height", 0.4 },
                { "dont_support_bridges",       false },
			});
			bool first_layer_ok, layer_min_ok, layer_max_ok;
            check(print, first_layer_ok, layer_min_ok, layer_max_ok);
            THEN("First layer height is honored")			{ REQUIRE(first_layer_ok == true); }
            THEN("No null or negative support layers")		{ REQUIRE(layer_min_ok == true); }
            THEN("No layers thicker than nozzle diameter")	{ REQUIRE(layer_max_ok == true); }
        }
        WHEN("Layer height = 0.2 and first layer height = 0.3") {
			Slic3r::Print print;
			Slic3r::Test::init_and_process_print({ mesh }, print, {
                { "enable_support",             1 },
                { "layer_height",               0.2 },
                { "initial_layer_print_height", 0.3 },
                { "dont_support_bridges",       false },
            });
            bool first_layer_ok, layer_min_ok, layer_max_ok;
            check(print, first_layer_ok, layer_min_ok, layer_max_ok);
            THEN("First layer height is honored")			{ REQUIRE(first_layer_ok == true); }
            THEN("No null or negative support layers")		{ REQUIRE(layer_min_ok == true); }
            THEN("No layers thicker than nozzle diameter")	{ REQUIRE(layer_max_ok == true); }
        }
    }
}


// Kobra Slicer: Sphere/Ball support (Jason, 20/12/2026). His design, proven on the Cat_Ballv2
// plate 17/12: a bigger brim plus three vertical masts with concave tops, under the ball halfway
// along the underside between the bed contact and the widest point (45 degrees on a sphere).
TEST_CASE("Sphere/Ball support: three masts halfway up the underside", "[SupportMaterial][Sphere]")
{
    auto sphere_print = [](Slic3r::Print &print, const char *support_type, const char *brim_type) {
        Slic3r::Test::init_and_process_print({ TestMesh::sphere_50mm }, print, {
            { "enable_support",             1 },
            { "support_type",               support_type },
            { "brim_type",                  brim_type },
            { "skirt_loops",                0 },
            { "initial_layer_print_height", 0.3 },
            { "layer_height",               0.2 },
        });
    };
    auto islands_of = [](const Slic3r::Print &print) {
        std::vector<std::pair<double, ExPolygons>> out;
        for (const SupportLayer *sl : print.objects().front()->support_layers())
            if (!sl->support_islands.empty())
                out.emplace_back(sl->print_z, sl->support_islands);
        return out;
    };

    Slic3r::Print print;
    sphere_print(print, "sphere", "no_brim");
    const PrintObject &object = *print.objects().front();
    const double R = object.layers().back()->print_z / 2.;
    // Ball axis = centre of the widest slice.
    const Layer *widest = object.layers().front();
    for (const Layer *l : object.layers())
        if (area(l->lslices) > area(widest->lslices)) widest = l;
    const Point centre = get_extents(widest->lslices).center();

    const auto supports = islands_of(print);
    REQUIRE(!supports.empty());

    SECTION("three masts at the bed, 45 degrees round the underside") {
        const ExPolygons &bottom = supports.front().second;
        REQUIRE(bottom.size() == 3);
        const double d = R * std::sin(PI / 4.);
        std::vector<Vec2d> c;
        for (const ExPolygon &e : bottom) {
            const Point pc = get_extents(e).center();
            c.emplace_back(unscale<double>(pc.x() - centre.x()), unscale<double>(pc.y() - centre.y()));
            INFO("mast at " << c.back().norm() << " mm from the axis, expected " << d << ", footprint " << unscale<double>(get_extents(e).size().x()) << " x " << unscale<double>(get_extents(e).size().y()) << " mm");
            REQUIRE_THAT(c.back().norm(), Catch::Matchers::WithinAbs(d, 3.));
        }
        // evenly spread: 120 degrees apart
        for (size_t i = 0; i < 3; ++i)
            REQUIRE_THAT((c[i] - c[(i + 1) % 3]).norm(), Catch::Matchers::WithinAbs(d * std::sqrt(3.), 5.));
    }
    SECTION("masts stop at the ball (concave tops), well under the widest point") {
        const double top = supports.back().first;
        INFO("support top " << top << " mm, 45-degree point " << R * (1. - std::cos(PI / 4.)));
        REQUIRE(top > R * (1. - std::cos(PI / 4.)) - 3.);
        REQUIRE(top < R * (1. - std::cos(PI / 4.)) + 5.);
    }
    SECTION("Normal (manual) on the same ball makes no support: the masts are Sphere/Ball's own") {
        Slic3r::Print manual;
        sphere_print(manual, "normal(manual)", "no_brim");
        REQUIRE(islands_of(manual).empty());
    }
    SECTION("Sphere/Ball always gets the smart brim, even with the brim set to none") {
        auto brim_lines = [](Slic3r::Print &p) {
            size_t n = 0;
            for (const auto &pair : p.get_brimMap()) {
                Polylines lines;
                pair.second.collect_polylines(lines);
                n += lines.size();
            }
            return n;
        };
        REQUIRE(brim_lines(print) > 0);
        Slic3r::Print plain;
        sphere_print(plain, "normal(manual)", "no_brim");
        REQUIRE(brim_lines(plain) == 0);
    }
}
