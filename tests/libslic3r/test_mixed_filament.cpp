#include <catch2/catch_all.hpp>

#include <libslic3r/MixedFilament.hpp>

#include <algorithm>
#include <string>

using namespace Slic3r;

// Run a blend out over `layers` layers and return the physical tools it asks
// for, as digits, so an expectation reads the way the print looks: "12121212".
static std::string run(const MixedFilaments &m, unsigned int id, size_t num_physical, int layers,
                       int perimeter = 0)
{
    std::string s;
    for (int i = 0; i < layers; ++i)
        s += char('0' + m.resolve_perimeter(id, num_physical, i, perimeter));
    return s;
}

TEST_CASE("Four tools give the six pairs, in order", "[MixedFilament]")
{
    const MixedFilaments p = MixedFilaments::all_pairs(4);
    REQUIRE(p.size() == 6);
    CHECK(p.blends[0].name == "1/2");
    CHECK(p.blends[1].name == "1/3");
    CHECK(p.blends[2].name == "1/4");
    CHECK(p.blends[3].name == "2/3");
    CHECK(p.blends[4].name == "2/4");
    CHECK(p.blends[5].name == "3/4");
    // four solids plus six blends is the ten colours the feature exists for
    CHECK(p.max_filament_id(4) == 10);
}

TEST_CASE("Virtual ids sit above the physical count", "[MixedFilament]")
{
    CHECK(MixedFilaments::mixed_index_from_filament_id(1, 4) == -1);
    CHECK(MixedFilaments::mixed_index_from_filament_id(4, 4) == -1);
    CHECK(MixedFilaments::mixed_index_from_filament_id(5, 4) == 0);
    CHECK(MixedFilaments::mixed_index_from_filament_id(10, 4) == 5);
    CHECK(MixedFilaments::filament_id_from_mixed_index(0, 4) == 5);
}

TEST_CASE("An ordinary filament is never touched", "[MixedFilament]")
{
    const MixedFilaments p = MixedFilaments::all_pairs(4);
    for (unsigned int id = 1; id <= 4; ++id)
        for (int layer = 0; layer < 7; ++layer)
            CHECK(p.resolve(id, 4, layer) == id);
    // and an id with no recipe behind it comes straight back, rather than
    // being silently turned into something else
    CHECK(p.resolve(99, 4, 0) == 99);
}

TEST_CASE("A pair alternates layer by layer", "[MixedFilament]")
{
    const MixedFilaments p = MixedFilaments::all_pairs(4);
    CHECK(run(p, 5, 4, 8) == "12121212");    // 1/2
    CHECK(run(p, 10, 4, 8) == "34343434");   // 3/4
}

TEST_CASE("Uneven weights spread the minority layer instead of blocking it", "[MixedFilament]")
{
    // Blocking a 1:2 cadence gives 1 2 2 | 1 2 2, which stacks the single
    // layer of component A at one end of every cycle and stripes more
    // visibly. Even distribution gives 2 1 2, same ratio, finer pitch.
    MixedFilaments m;
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 2}};
    m.blends.push_back(b);
    CHECK(run(m, 5, 4, 6) == "212212");

    MixedFilaments m3;
    MixedBlend b3;
    b3.components = {MixedComponent{1, 1}, MixedComponent{2, 3}};
    m3.blends.push_back(b3);
    const std::string cycle = run(m3, 5, 4, 4);
    CHECK(std::count(cycle.begin(), cycle.end(), '1') == 1);
    CHECK(std::count(cycle.begin(), cycle.end(), '2') == 3);
}

TEST_CASE("A pattern string overrides the weights", "[MixedFilament]")
{
    MixedFilaments m;
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    b.pattern = "1112";
    m.blends.push_back(b);
    CHECK(run(m, 5, 4, 8) == "11121112");

    // '3'-'9' name a physical filament outright, so a blend can reach a tool
    // that is not one of its two components
    MixedFilaments mx;
    MixedBlend bx;
    bx.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    bx.pattern = "123";
    mx.blends.push_back(bx);
    CHECK(run(mx, 5, 4, 6) == "123123");

    // separators are tolerated, so a hand-typed pattern works
    MixedFilaments ms;
    MixedBlend bs;
    bs.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    bs.pattern = "1 1 1 2";
    ms.blends.push_back(bs);
    CHECK(run(ms, 5, 4, 4) == "1112");
}

TEST_CASE("Perimeter groups let the outer and inner walls run opposite", "[MixedFilament]")
{
    MixedFilaments m;
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    b.pattern = "12,21";
    m.blends.push_back(b);
    CHECK(run(m, 5, 4, 4, 0) == "1212");
    CHECK(run(m, 5, 4, 4, 1) == "2121");
    // a wall with more perimeters than the pattern has groups keeps working
    CHECK(run(m, 5, 4, 4, 9) == "2121");
}

TEST_CASE("A blend never asks for a tool the machine has not got", "[MixedFilament]")
{
    // This is the one that must not fail. Returning a virtual id, or a tool
    // index past the end, would be a bad gcode rather than a bad colour.
    MixedFilaments mo;
    MixedBlend bo;
    bo.components = {MixedComponent{1, 1}, MixedComponent{7, 1}};
    mo.blends.push_back(bo);
    for (int layer = 0; layer < 6; ++layer) {
        const unsigned int t = mo.resolve(5, 4, layer);
        CHECK(t >= 1);
        CHECK(t <= 4);
    }

    MixedFilaments mb;
    mb.blends.push_back(MixedBlend{});    // a recipe with nothing in it
    const unsigned int t = mb.resolve(5, 4, 0);
    CHECK(t >= 1);
    CHECK(t <= 4);
}

TEST_CASE("Negative layer indices are safe", "[MixedFilament]")
{
    // Orca's own layer_num is -1 before the first layer, so this is not
    // hypothetical, and a negative modulus would index out of the sequence.
    const MixedFilaments p = MixedFilaments::all_pairs(4);
    for (int layer = -8; layer < 0; ++layer) {
        const unsigned int t = p.resolve(5, 4, layer);
        CHECK(t >= 1);
        CHECK(t <= 4);
    }
}

TEST_CASE("A blend survives being written to a project and read back", "[MixedFilament]")
{
    MixedFilaments m = MixedFilaments::all_pairs(4);
    m.blends[0].pattern = "1112";
    const std::vector<std::string> rows = m.to_config();
    REQUIRE(rows.size() == 6);
    CHECK(rows[0] == "1,2;1,1;1112;1/2");
    CHECK(rows[5] == "3,4;1,1;;3/4");

    const MixedFilaments back = MixedFilaments::from_config(rows);
    REQUIRE(back.size() == 6);
    for (size_t i = 0; i < 6; ++i) {
        CHECK(back.blends[i].components == m.blends[i].components);
        CHECK(back.blends[i].pattern == m.blends[i].pattern);
        CHECK(back.blends[i].name == m.blends[i].name);
    }
    // and it still resolves the same way afterwards, which is the point
    for (int layer = 0; layer < 8; ++layer)
        CHECK(back.resolve(10, 4, layer) == m.resolve(10, 4, layer));
}

TEST_CASE("A recipe that does not parse is dropped, not guessed at", "[MixedFilament]")
{
    // A missing blend leaves a region unpainted, which someone notices.
    // A guessed one prints the wrong colour, which they may not.
    const std::vector<std::string> rows = {
        "1,2;1,1;;good",        // keep
        "",                     // blank
        "1,2",                  // no weights at all
        "1,2;1",                // counts do not match
        "0,2;1,1;;zero",        // filament 0 does not exist
        "1,2;0,1;;noweight",    // a component that owns no layers is not a blend
        "x,2;1,1;;rubbish",     // not a number
        "1,2;1,1;;also good",   // keep
    };
    const MixedFilaments m = MixedFilaments::from_config(rows);
    REQUIRE(m.size() == 2);
    CHECK(m.blends[0].name == "good");
    CHECK(m.blends[1].name == "also good");
}

TEST_CASE("A blend with no name gets one from its components", "[MixedFilament]")
{
    const MixedFilaments m = MixedFilaments::from_config({"2,4;1,3; ; "});
    REQUIRE(m.size() == 1);
    CHECK(m.blends[0].name == "2/4");
    CHECK(m.blends[0].components[1].weight == 3);
}

TEST_CASE("The painted-state ceiling counts blends, not just filaments", "[MixedFilament]")
{
    // This is the number Model.cpp's clamp has to be given. Hand it the
    // filament count alone and every blend region is wiped to unpainted.
    const MixedFilaments m = MixedFilaments::all_pairs(4);
    CHECK(m.max_filament_id(4) == 10);
    CHECK(MixedFilaments().max_filament_id(4) == 4);
}

TEST_CASE("What a blend looks like depends on whether light gets through it",
          "[MixedFilament]")
{
    const std::vector<std::string> fil = {"#000000", "#FFFFFF"};
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};

    // OPAQUE, which is what painting a wall actually is: you see the outer
    // surface of alternating layers, the eye averages radiance, so the maths
    // happens in linear light and black + white reads as a mid grey.
    const std::string opaque = mixed_blend_colour(b, fil, BlendOptics::Opaque);
    CHECK(opaque == "#BCBCBC");

    // TRANSLUCENT, which is what FullSpectrum measured (0.08 mm sidewalls):
    // light passes through one layer into the next, so Kubelka-Munk applies
    // and the dark component dominates almost completely. Correct physics for
    // that case, and nowhere near right for ours -- which is exactly why the
    // default is Opaque.
    const std::string thru = mixed_blend_colour(b, fil, BlendOptics::Translucent);
    CHECK(thru == "#010101");

    CHECK(opaque != thru);
}

TEST_CASE("A blend of a colour with itself is that colour", "[MixedFilament]")
{
    // If this ever fails, every preview in the gizmo is lying.
    const std::vector<std::string> fil = {"#D61416", "#D61416", "#27231F"};
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 3}};
    CHECK(mixed_blend_colour(b, fil, BlendOptics::Opaque) == "#D61416");
    CHECK(mixed_blend_colour(b, fil, BlendOptics::Translucent) == "#D61416");
}

TEST_CASE("Weighting shifts the blend towards the heavier filament", "[MixedFilament]")
{
    const std::vector<std::string> fil = {"#000000", "#FFFFFF"};
    auto grey = [&](int wa, int wb) {
        MixedBlend b;
        b.components = {MixedComponent{1, wa}, MixedComponent{2, wb}};
        const std::string h = mixed_blend_colour(b, fil, BlendOptics::Opaque);
        return std::stoi(h.substr(1, 2), nullptr, 16);
    };
    CHECK(grey(3, 1) < grey(1, 1));
    CHECK(grey(1, 1) < grey(1, 3));
}

TEST_CASE("A blend naming a filament that is not loaded does not crash",
          "[MixedFilament]")
{
    const std::vector<std::string> fil = {"#000000"};
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{9, 1}};
    // filament 9 is ignored rather than read off the end of the list
    CHECK(mixed_blend_colour(b, fil, BlendOptics::Opaque) == "#000000");

    MixedBlend none;
    none.components = {MixedComponent{9, 1}};
    CHECK(mixed_blend_colour(none, fil, BlendOptics::Opaque) == "#808080");

    const std::vector<std::string> junk = {"not a colour", "#FFFFFF"};
    MixedBlend j;
    j.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    CHECK(mixed_blend_colour(j, junk, BlendOptics::Opaque) == "#808080");
}

// ---------------------------------------------------------------------------
// Backlit blends, added v1.2.1
//
// The flag is a PREDICTION flag. It must never reach the G-code: a blend lit
// from inside alternates exactly as one viewed by reflected light, and the
// first test below is the one that matters.
// ---------------------------------------------------------------------------

TEST_CASE("Lighting mode changes the predicted colour and NOTHING else", "[MixedFilament]")
{
    MixedFilaments off, on;
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    off.blends.push_back(b);
    b.lighting = MixedBlend::Lighting::ThroughLayers;
    on.blends.push_back(b);

    // identical resolution on every layer, which is what the slicer uses
    for (int layer = -2; layer < 40; ++layer)
        CHECK(off.resolve(3, 2, layer) == on.resolve(3, 2, layer));
    for (int perim = 0; perim < 4; ++perim)
        CHECK(off.resolve_perimeter(3, 2, 7, perim) == on.resolve_perimeter(3, 2, 7, perim));
}

TEST_CASE("Through-layers black and white goes dark, reflected does not", "[MixedFilament]")
{
    const std::vector<std::string> fil = {"#000000", "#FFFFFF"};
    MixedBlend b;
    b.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};

    const std::string lit  = mixed_blend_colour(b, fil, BlendOptics::Translucent);
    const std::string refl = mixed_blend_colour(b, fil, BlendOptics::Opaque);

    const int l = std::stoi(lit.substr(1, 2), nullptr, 16);
    const int r = std::stoi(refl.substr(1, 2), nullptr, 16);
    CHECK(r > 150);          // reflective lands near #BCBCBC
    CHECK(l < 40);           // through a filter stack the black dominates
    CHECK(l < r);
}

TEST_CASE("The lighting mode survives a save and reload", "[MixedFilament]")
{
    MixedBlend b;
    b.components = {MixedComponent{2, 1}, MixedComponent{4, 3}};
    b.name    = "shade";
    b.lighting = MixedBlend::Lighting::ThroughLayers;

    MixedBlend back;
    REQUIRE(mixed_blend_from_string(mixed_blend_to_string(b), back));
    CHECK(back.lighting == MixedBlend::Lighting::ThroughLayers);
    CHECK(back.components == b.components);
    CHECK(back.name == "shade");
    CHECK(back == b);

    b.lighting = MixedBlend::Lighting::Reflected;
    REQUIRE(mixed_blend_from_string(mixed_blend_to_string(b), back));
    CHECK(back.lighting == MixedBlend::Lighting::Reflected);
}

TEST_CASE("A v1.2.0 project without the field loads as reflected", "[MixedFilament]")
{
    MixedBlend b;
    REQUIRE(mixed_blend_from_string("2,4;1,1;;2/4", b));
    CHECK(b.lighting == MixedBlend::Lighting::Reflected);
    CHECK(b.components.size() == 2);
    CHECK(b.name == "2/4");

    // and a row from some future build with more fields still parses
    MixedBlend f;
    REQUIRE(mixed_blend_from_string("2,4;1,1;;2/4;2;something;else", f));
    CHECK(f.lighting == MixedBlend::Lighting::ThroughLayers);
}

TEST_CASE("Two blends of the same pair differing only in lighting are not equal",
          "[MixedFilament]")
{
    MixedBlend a, b;
    a.components = b.components = {MixedComponent{1, 1}, MixedComponent{2, 1}};
    b.lighting = MixedBlend::Lighting::ThroughLayers;
    CHECK_FALSE(a == b);
}

TEST_CASE("A v1.2.1 file's backlit flag still reads as through-layers", "[MixedFilament]")
{
    // v1.2.1 wrote ";1" to mean backlit, which meant light through the stack.
    // The field is now a 3-way mode where 2 is that case, so "1" has to be
    // read as ThroughLayers or every existing backlit blend would silently
    // revert to a reflected prediction on load.
    MixedBlend b;
    REQUIRE(mixed_blend_from_string("2,4;1,1;;2/4 lit;1", b));
    CHECK(b.lighting == MixedBlend::Lighting::ThroughLayers);
}
