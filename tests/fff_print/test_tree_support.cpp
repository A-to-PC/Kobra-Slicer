#include <catch2/catch_all.hpp>

#include <cmath>

#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/PrintConfig.hpp"

#include "test_data.hpp"

using namespace Slic3r;
using namespace Slic3r::Test;

// First tree-support tests in the project. Kept comparative (A vs B on the
// same build) rather than golden-numbered: CI runs these on one platform
// only and clipper results drift across versions.

TEST_CASE("TreeSupport: legacy tree styles still generate supports", "[TreeSupport]")
{
    // Tree Strata (its own style) builds from the bed only with trunks outside the part. This mesh's
    // overhangs sit over its own lower parts, so Tree Strata rightly makes none here; it is checked on the
    // bridge below. Tree Strong is Orca's again (Jason, 28/12/2026) and is checked here.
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

// Jason, 20/12/2026: "remove mangrove and forget it for nw". A project saved with the Mangrove style still
// opens: the style comes back as Tree Slim, the tree it was built on.
TEST_CASE("TreeSupport: a saved Mangrove project loads as Tree Slim", "[TreeSupport][Config]")
{
    DynamicPrintConfig config;
    config.set_deserialize_strict({ { "support_style", "mangrove" } });
    REQUIRE(config.opt_enum<SupportMaterialStyle>("support_style") == smsTreeSlim);

    const ConfigOptionDef *def = print_config_def.get("support_style");
    REQUIRE(def != nullptr);
    for (const std::string &v : def->enum_values)
        REQUIRE(v != "mangrove");
}

// Tree Strata is its own style next to Tree Strong, not in place of it (Jason, 28/12/2026: "I asked for
// tree strata to be built from tree strong not in place of").
TEST_CASE("TreeSupport: Tree Strong and Tree Strata are both in the list", "[TreeSupport][TreeStrata][Config]")
{
    const ConfigOptionDef *def = print_config_def.get("support_style");
    REQUIRE(def != nullptr);
    REQUIRE(def->enum_values.size() == def->enum_labels.size());
    int strong = -1, strata = -1;
    for (size_t i = 0; i < def->enum_values.size(); ++i) {
        if (def->enum_values[i] == "tree_strong") strong = int(i);
        if (def->enum_values[i] == "tree_strata") strata = int(i);
    }
    REQUIRE(strong >= 0);
    REQUIRE(strata >= 0);
    REQUIRE(def->enum_labels[strong] == "Tree Strong");
    REQUIRE(def->enum_labels[strata] == "Tree Strata");
    // The GUI picks labels by the enum's int, so each key's place must match its value.
    REQUIRE(strong == int(smsTreeStrong));
    REQUIRE(strata == int(smsTreeStrata));
    DynamicPrintConfig config;
    config.set_deserialize_strict({ { "support_style", "tree_strata" } });
    REQUIRE(config.opt_enum<SupportMaterialStyle>("support_style") == smsTreeStrata);
}

// A solid block from (x0, y0, z0) to (x1, y1, z1), mm.
static TriangleMesh strata_block(double x0, double y0, double z0, double x1, double y1, double z1)
{
    TriangleMesh m = make_cube(x1 - x0, y1 - y0, z1 - z0);
    m.translate(float(x0), float(y0), float(z0));
    return m;
}

static TriangleMesh strata_join(std::initializer_list<TriangleMesh> parts)
{
    TriangleMesh out;
    for (const TriangleMesh &m : parts) out.merge(m);
    return out;
}

// Everything a support layer covers (support_islands holds base, interface and contact areas).
static Polygons strata_support_area(const SupportLayer &l)
{
    Polygons out;
    for (const ExPolygons *set : { &l.support_islands, &l.base_areas })
        for (const ExPolygon &e : *set) polygons_append(out, to_polygons(e));
    return union_(out);
}

static double strata_mm2(const Polygons &p) { return area(p) * SCALING_FACTOR * SCALING_FACTOR; }

static void strata_slice(const TriangleMesh &mesh, Slic3r::Print &print)
{
    Slic3r::Test::init_and_process_print({ mesh }, print, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "tree_strata" },
        // The test arranges parts around the origin; a bed all round it so no support is cut at a bed edge.
        { "printable_area", "-200x-200,200x-200,200x200,-200x200" }
    });
}

// Tree Strata, never closed in (Jason, 20/12/2026): support may stand on the bed under the part where it
// stays open to the outside, never where the part closes around it. An upside-down box (four walls and a
// roof, open underneath) closes around everything under its roof.
TEST_CASE("TreeSupport: Tree Strata puts no support where the part closes around it", "[TreeSupport][TreeStrata]")
{
    const TriangleMesh box = strata_join({
        strata_block(0, 0, 0, 30, 2, 13), strata_block(0, 28, 0, 30, 30, 13),
        strata_block(0, 0, 0, 2, 30, 13), strata_block(28, 0, 0, 30, 30, 13),
        strata_block(0, 0, 12.5, 30, 30, 15) });
    Slic3r::Print print;
    strata_slice(box, print);
    const PrintObject &object = *print.objects().front();

    // The room inside the walls, from a layer half way up, pulled in 0.5 mm.
    const Layer *mid = nullptr;
    for (const Layer *l : object.layers())
        if (l->print_z > 6. && l->print_z < 8.) { mid = l; break; }
    REQUIRE(mid != nullptr);
    Polygons room;
    for (const ExPolygon &e : mid->lslices)
        for (const Polygon &h : e.holes) { Polygon r = h; r.make_counter_clockwise(); room.emplace_back(r); }
    REQUIRE(strata_mm2(room) > 500.);
    room = shrink(room, scaled<float>(0.5));

    double inside_mm2 = 0.;
    for (const SupportLayer *l : object.support_layers())
        inside_mm2 += strata_mm2(intersection(strata_support_area(*l), room));
    CAPTURE(inside_mm2);
    REQUIRE(inside_mm2 < 0.01);
}

// Under a bridge the support stays open to both sides, so it may stand on the bed under the roof
// (Jason, 20/12/2026: "if it is a bridge you have be under it anyway").
TEST_CASE("TreeSupport: Tree Strata may stand under a bridge", "[TreeSupport][TreeStrata]")
{
    Slic3r::Print print;
    Slic3r::Test::init_and_process_print({TestMesh::bridge}, print, {
        { "enable_support", 1 },
        { "support_type",   "tree(auto)" },
        { "support_style",  "tree_strata" }
    });
    const PrintObject &object = *print.objects().front();
    REQUIRE(!object.support_layers().empty());

    Polygons footprint;
    for (const Layer *layer : object.layers())
        for (const ExPolygon &island : layer->lslices)
            footprint.emplace_back(island.contour);
    footprint = union_(footprint);

    const Polygons on_bed = strata_support_area(*object.support_layers().front());
    const double under_mm2 = strata_mm2(intersection(on_bed, shrink(footprint, scaled<float>(1.))));
    CAPTURE(strata_mm2(on_bed), under_mm2);
    REQUIRE(under_mm2 > 1.);
}

// One side per tree (Jason, 20/12/2026: "if supporting from the back braches can not cross the middle on
// the model towards the front under any circumstance"). A thin wall with a shelf on each side: the support
// under the front shelf and the support under the back shelf are never one tree.
TEST_CASE("TreeSupport: Tree Strata trees never cross the model's middle", "[TreeSupport][TreeStrata]")
{
    const TriangleMesh wall = strata_join({
        strata_block(0, -1, 0, 40, 1, 25),
        strata_block(0, 0, 18, 40, 12, 20),
        strata_block(0, -12, 18, 40, 0, 20) });
    Slic3r::Print print;
    strata_slice(wall, print);
    const PrintObject &object = *print.objects().front();
    REQUIRE(!object.support_layers().empty());

    // The middle, in the object's own coordinates: half way across its depth.
    BoundingBox bb;
    for (const Layer *l : object.layers()) bb.merge(get_extents(l->lslices));
    const coord_t mid = (bb.min.y() + bb.max.y()) / 2;
    const coord_t w   = bb.max.x() - bb.min.x() + scaled<coord_t>(200.);

    // An island that reaches 4 mm past the middle on both sides is one tree on both sides.
    const Polygon front = { { bb.min.x() - w, mid + scaled<coord_t>(4.) }, { bb.max.x() + w, mid + scaled<coord_t>(4.) },
                            { bb.max.x() + w, mid + w }, { bb.min.x() - w, mid + w } };
    const Polygon back  = { { bb.min.x() - w, mid - w }, { bb.max.x() + w, mid - w },
                            { bb.max.x() + w, mid - scaled<coord_t>(4.) }, { bb.min.x() - w, mid - scaled<coord_t>(4.) } };
    double front_mm2 = 0., back_mm2 = 0.;
    int both = 0;
    for (const SupportLayer *l : object.support_layers())
        for (const ExPolygon &island : union_ex(strata_support_area(*l))) {
            const double f = strata_mm2(intersection(to_polygons(island), Polygons{ front }));
            const double b = strata_mm2(intersection(to_polygons(island), Polygons{ back }));
            front_mm2 += f; back_mm2 += b;
            if (f > 0.01 && b > 0.01) ++both;
        }
    CAPTURE(front_mm2, back_mm2, both);
    REQUIRE(front_mm2 > 1.);
    REQUIRE(back_mm2 > 1.);
    REQUIRE(both == 0);
}

// Support ceiling (Jason, 21/12/2026): "another hard ceiling is 25% of model filament is max allowed to be used
// by support", then "make it 50%". A wide roof on a pillar needs more support than half the part's filament;
// Tree Strata keeps the most needed support and stops at half.
TEST_CASE("TreeSupport: Tree Strata support uses at most 50% of the part's filament", "[TreeSupport][TreeStrata]")
{
    const TriangleMesh roof = strata_join({
        strata_block(-4, -4, 0, 4, 4, 30),
        strata_block(-20, -20, 30, 20, 20, 33) });
    Slic3r::Print print;
    strata_slice(roof, print);
    const PrintObject &object = *print.objects().front();

    double model = 0., support = 0.;
    for (const Layer *layer : object.layers())
        for (const LayerRegion *region : layer->regions())
            model += region->perimeters.total_volume() + region->fills.total_volume();
    for (const SupportLayer *l : object.support_layers())
        support += l->support_fills.total_volume();
    CAPTURE(model, support, support / model);
    REQUIRE(model > 0.);
    REQUIRE(support > 0.);
    REQUIRE(support <= 0.50 * model * 1.0001);
}
