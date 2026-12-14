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

static size_t total_base_island_count(const PrintObject *object)
{
    size_t count = 0;
    for (const SupportLayer *layer : object->support_layers())
        count += layer->base_areas.size();
    return count;
}

TEST_CASE("TreeSupport: mangrove enum value and serialization key", "[TreeSupport][Config]")
{
    // Tail-append invariant: GUI style filters index enum_values/enum_labels
    // by the raw enum int (Tab.cpp), so the enum, the serialization keys map
    // and the option definition lists must stay order-identical forever.
    const auto &keys = ConfigOptionEnum<SupportMaterialStyle>::get_enum_values();
    REQUIRE(keys.count("mangrove") == 1);
    REQUIRE(keys.at("mangrove") == int(smsMangrove));
    REQUIRE(int(smsMangrove) == 7);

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

TEST_CASE("TreeSupport: mangrove generates thin trunks", "[TreeSupport]")
{
    Slic3r::Print strong;
    Slic3r::Test::init_and_process_print({TestMesh::overhang}, strong, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "tree_strong" }
    });
    const PrintObject *strong_object = strong.objects().front();
    REQUIRE(!strong_object->support_layers().empty());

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
    // (calc_branch_radius), so raw areas converge with height and merged
    // bands blur them further; comparing equivalent radii (sqrt of area)
    // keeps the bound meaningful in both regimes. Base radii differ 3x;
    // after shared additive growth the equivalent-radius ratio on a short
    // test mesh stays well under 0.5 (measured ~0.37 band regime).
    auto layer_at_z = [](const PrintObject *object) -> const SupportLayer * {
        for (const SupportLayer *layer : object->support_layers())
            if (layer->print_z >= 1.0 && !layer->base_areas.empty())
                return layer;
        return nullptr;
    };
    const SupportLayer *strong_mid   = layer_at_z(strong_object);
    const SupportLayer *mangrove_mid = layer_at_z(mangrove_object);
    REQUIRE(strong_mid != nullptr);
    REQUIRE(mangrove_mid != nullptr);

    const double strong_largest   = largest_base_area(strong_mid);
    const double mangrove_largest = largest_base_area(mangrove_mid);
    REQUIRE(strong_largest > 0.);
    REQUIRE(mangrove_largest > 0.);
    INFO("equivalent-radius ratio mangrove/strong = " << std::sqrt(mangrove_largest / strong_largest));
    REQUIRE(std::sqrt(mangrove_largest) < 0.5 * std::sqrt(strong_largest));

    // Material claim: thinner trunks beat denser seeding, total support
    // cross-section shrinks overall.
    REQUIRE(total_base_area(mangrove_object) < total_base_area(strong_object));
}

TEST_CASE("TreeSupport: mangrove seeds contacts at least as densely as tree_strong", "[TreeSupport]")
{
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

    // Mangrove's seeding step is exactly half of tree_strong's in every
    // config regime (point_spread and the bridge-length floor both halve),
    // giving ~4x interior grid candidates and 2x edge contacts. Node merging
    // still runs for both styles, but it cannot collapse a 4x-denser seeding
    // below parity on this mesh, so strictly more distinct base islands is
    // the behavior this change exists to produce.
    const size_t strong_islands   = total_base_island_count(strong.objects().front());
    const size_t mangrove_islands = total_base_island_count(mangrove.objects().front());
    INFO("base islands: mangrove=" << mangrove_islands << " strong=" << strong_islands);
    REQUIRE(mangrove_islands > strong_islands);
}
