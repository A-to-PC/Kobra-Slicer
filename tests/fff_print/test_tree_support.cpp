#include <catch2/catch_all.hpp>

#include <cmath>

#include "libslic3r/Layer.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"

#include "test_data.hpp"

using namespace Slic3r;
using namespace Slic3r::Test;

// First tree-support tests in the project. Kept comparative (A vs B on the
// same build) rather than golden-numbered: CI runs these on one platform
// only and clipper results drift across versions.

static double largest_base_area(const SupportLayer *layer)
{
    double largest = 0.;
    for (const ExPolygon &expoly : layer->base_areas)
        largest = std::max(largest, expoly.area());
    return largest;
}

static double total_base_area(const PrintObject *object)
{
    double total = 0.;
    for (const SupportLayer *layer : object->support_layers())
        for (const ExPolygon &expoly : layer->base_areas)
            total += expoly.area();
    return total;
}

// Feet planted at the bed: island count of the lowest support layer that has
// any base area. Cross-layer island sums measure fragmentation x layer count
// (two clean trunks over 80 layers read as 160), so consolidation must be
// judged where the trunks land.
static size_t bed_island_count(const PrintObject *object)
{
    for (const SupportLayer *layer : object->support_layers())
        if (!layer->base_areas.empty())
            return layer->base_areas.size();
    return 0;
}

TEST_CASE("TreeSupport: mangrove enum value and serialization key", "[TreeSupport][Config]")
{
    // Tail-append invariant: GUI style filters index enum_values/enum_labels
    // by the raw enum int (Tab.cpp), so the enum, the serialization keys map
    // and the option definition lists must stay order-identical forever.
    const auto &keys = ConfigOptionEnum<SupportMaterialStyle>::get_enum_values();
    REQUIRE(keys.count("mangrove") == 1);
    REQUIRE(keys.at("mangrove") == int(smsMangrove));
    REQUIRE(int(smsMangrove) == 8); // after Sphere/Ball (7), merged 20/12/2026

    const ConfigOptionDef *def = print_config_def.get("support_style");
    REQUIRE(def != nullptr);
    REQUIRE(def->enum_values.size() == def->enum_labels.size());
    REQUIRE(def->enum_values.back() == "mangrove");
    for (size_t i = 0; i < def->enum_values.size(); ++i) {
        REQUIRE(keys.count(def->enum_values[i]) == 1);
        REQUIRE(keys.at(def->enum_values[i]) == int(i));
    }

    // String <-> enum round trip, the same path 3mf/JSON presets go through.
    ConfigOptionEnum<SupportMaterialStyle> opt;
    REQUIRE(opt.deserialize("mangrove"));
    REQUIRE(opt.value == smsMangrove);
    REQUIRE(opt.serialize() == "mangrove");
}

TEST_CASE("TreeSupport: legacy tree styles still generate supports", "[TreeSupport]")
{
    for (const char *style : {"tree_slim", "tree_strong", "tree_hybrid"}) {
        DYNAMIC_SECTION("style " << style) {
            Slic3r::Print print;
            Slic3r::Test::init_and_process_print({TestMesh::overhang}, print, {
                { "enable_support", 1 },
                { "support_type",   "tree(auto)" },
                { "support_style",  style }
            });
            REQUIRE(!print.objects().front()->support_layers().empty());
        }
    }
}

TEST_CASE("TreeSupport: mangrove is a thinner tree_slim", "[TreeSupport]")
{
    // Mangrove shares tree_slim's movement and merge rules; the only
    // difference is the 1/3 base radius. Same geometry therefore must
    // produce strictly thinner members and less total base cross-section.
    Slic3r::Print slim;
    Slic3r::Test::init_and_process_print({TestMesh::overhang}, slim, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "tree_slim" }
    });
    const PrintObject *slim_object = slim.objects().front();
    REQUIRE(!slim_object->support_layers().empty());

    Slic3r::Print mangrove;
    Slic3r::Test::init_and_process_print({TestMesh::overhang}, mangrove, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "mangrove" }
    });
    const PrintObject *mangrove_object = mangrove.objects().front();
    REQUIRE(!mangrove_object->support_layers().empty());

    // Compare a trunk cross-section away from the first-layer flare and away
    // from the canopy: the first support layer at or above 1mm print_z, so
    // the sample sits in the trunk region however the layer stack is planned.
    // Radius growth down the trunk is additive and shared between styles
    // (calc_branch_radius), so equivalent radii (sqrt of area) compare the
    // base-radius difference without the raw-area blur of merged bands.
    auto layer_at_z = [](const PrintObject *object) -> const SupportLayer * {
        for (const SupportLayer *layer : object->support_layers())
            if (layer->print_z >= 1.0 && !layer->base_areas.empty())
                return layer;
        return nullptr;
    };
    const SupportLayer *slim_mid     = layer_at_z(slim_object);
    const SupportLayer *mangrove_mid = layer_at_z(mangrove_object);
    REQUIRE(slim_mid != nullptr);
    REQUIRE(mangrove_mid != nullptr);

    const double slim_largest     = largest_base_area(slim_mid);
    const double mangrove_largest = largest_base_area(mangrove_mid);
    REQUIRE(slim_largest > 0.);
    REQUIRE(mangrove_largest > 0.);
    INFO("equivalent-radius ratio mangrove/slim = " << std::sqrt(mangrove_largest / slim_largest));
    REQUIRE(std::sqrt(mangrove_largest) < std::sqrt(slim_largest));

    REQUIRE(total_base_area(mangrove_object) < total_base_area(slim_object));
}

TEST_CASE("TreeSupport: mangrove consolidates instead of carpeting", "[TreeSupport]")
{
    // The 15 Dec retune: mangrove converges branch tips into few thin trunks
    // (slim-style movement from the first layer below the contact) instead of
    // dropping one column per contact. Against tree_strong - whose movement
    // rules resist convergence - mangrove must never produce MORE distinct
    // base islands, and with 1/3 radius on top its bed cross-section must be
    // far smaller. This is the regression test for the Airless-ball carpet
    // failure (99g of support under a 51g model).
    Slic3r::Print strong;
    Slic3r::Test::init_and_process_print({TestMesh::overhang}, strong, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "tree_strong" }
    });

    Slic3r::Print mangrove;
    Slic3r::Test::init_and_process_print({TestMesh::overhang}, mangrove, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "mangrove" }
    });

    const size_t strong_feet   = bed_island_count(strong.objects().front());
    const size_t mangrove_feet = bed_island_count(mangrove.objects().front());
    INFO("bed feet: mangrove=" << mangrove_feet << " strong=" << strong_feet);
    REQUIRE(mangrove_feet > 0);
    REQUIRE(mangrove_feet <= strong_feet);

    REQUIRE(total_base_area(mangrove.objects().front()) < total_base_area(strong.objects().front()));
}

// Placement-first Mangrove (Jason, 15 Dec 2026): "One trunk in each corner around the model ... no more than one
// trunk in every corner", 2 or 3 roots on the non-model side. Judged on the mushroom (the ball's own support is only
// its bottom 2 mm) at the bed: every strand must come down on a corner trunk, so nothing stands on the bed under the
// middle of a slab edge (halfway between two corners, where straight-down columns would be). Mid-height is not used:
// at a 40 deg climb a branch moves ~10 mm sideways in 12 mm of drop and the far tips are ~20 mm from their corner, so
// branches are still joining there. Island counts are not used either: thick straight columns merge into one blob.
TEST_CASE("TreeSupport: mangrove places at most one trunk per corner", "[TreeSupport][Mangrove]")
{
    // The plan's mushroom: a 10x10x25 pillar under a 40x40x5 slab, so the support is 25 mm of trunk.
    TriangleMesh mushroom = Slic3r::make_cube(10., 10., 25.);
    TriangleMesh slab     = Slic3r::make_cube(40., 40., 5.);
    slab.translate(-15.f, -15.f, 25.f);
    mushroom.merge(slab);
    Slic3r::Print print;
    Slic3r::Test::init_and_process_print({ mushroom }, print, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "mangrove" },
        // the harness arranges round the origin, so centre the bed there too (trunk spots must be on the bed)
        { "printable_area", "-100x-100,100x-100,100x100,-100x100" },
        { "layer_height",   0.2 },
        { "initial_layer_print_height", 0.3 },
    });
    const PrintObject *object = print.objects().front();
    std::vector<const SupportLayer *> with_support;
    for (const SupportLayer *layer : object->support_layers())
        if (!layer->base_areas.empty() || !layer->support_islands.empty())
            with_support.push_back(layer);
    REQUIRE(!with_support.empty());
    const SupportLayer *bed = with_support.front();
    const ExPolygons &islands = bed->base_areas.empty() ? bed->support_islands : bed->base_areas;
    REQUIRE(islands.size() >= 1);
    const BoundingBox slab_box = get_extents(object->layers().back()->lslices);
    const Point c = slab_box.center();
    const coord_t hx = slab_box.size().x() / 2, hy = slab_box.size().y() / 2;
    const Point edge_mids[4] = { c + Point(0, -hy), c + Point(hx, 0), c + Point(0, hy), c + Point(-hx, 0) };
    int covered = 0;
    for (const Point &pt : edge_mids)
        for (const ExPolygon &ex : islands)
            if (ex.contains(pt)) { ++covered; break; }
    INFO("support top " << with_support.back()->print_z << " mm; on the bed (" << bed->print_z << " mm) "
         << islands.size() << " islands, " << covered << " of 4 slab-edge midpoints covered");
    REQUIRE(covered == 0);
}
