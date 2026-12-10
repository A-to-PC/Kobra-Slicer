///|/ Copyright (c) 2026 Jason Manning / A to PC
///|/
///|/ Layer-alternated blend filaments: an ID above the physical filament count
///|/ resolves, per layer, to one of the real tools it is made from. Written for
///|/ this fork; no code taken from any other project.
///|/
///|/ Kobra Slicer is released under the terms of the AGPLv3 or higher
///|/
#ifndef slic3r_MixedFilament_hpp_
#define slic3r_MixedFilament_hpp_

#include <string>
#include <vector>
#include <cstddef>

namespace Slic3r { class ModelObject; class DynamicPrintConfig; }

namespace Slic3r {

// ---------------------------------------------------------------------------
// WHAT THIS IS
//
// A "blend" is a colour the printer does not physically have, made by printing
// alternate layers in two (or more) of the colours it does. Black on one layer
// and white on the next reads as grey from any normal distance.
//
// It is NOT a new kind of paint. A blend is simply a FILAMENT ID ABOVE THE
// PHYSICAL COUNT. On a four-tool machine, IDs 1-4 are the real tools and 5, 6,
// 7 ... are blends. Everything that already understands "which filament is
// this region" keeps working; the only new question is "which real tool does
// filament 6 mean on layer 37", and resolve() below is the whole answer.
//
// WHY LAYER ALTERNATION IS AFFORDABLE HERE. On a single-nozzle multi-material
// machine every tool change flushes the shared melt zone, so alternating per
// layer would purge away more than it printed. The Flashforge Creator 5 Pro
// has four independent nozzles -- `"nozzle_diameter": ["0.4","0.4","0.4","0.4"]`,
// `single_extruder_multi_material: 0` -- so a change is a mechanical swap with
// no flush, and alternation costs almost nothing.
//
// WHAT IT CANNOT DO. Alternation blends in Z. It cannot blend a surface that
// IS a Z plane, so the flat top of a blended region comes out in whichever
// component printed last, not in the blend. Blends are for walls.
// ---------------------------------------------------------------------------

// One physical filament's share of a blend.
struct MixedComponent
{
    unsigned int filament_id = 0;   // 1-based physical filament
    int          weight      = 1;   // layers it owns per cycle

    bool operator==(const MixedComponent &o) const
        { return filament_id == o.filament_id && weight == o.weight; }
};

struct MixedBlend
{
    std::vector<MixedComponent> components;

    // Optional explicit cadence, which overrides the weights when set.
    // FullSpectrum's alphabet, kept identical on purpose:
    //    '1'      the blend's first component
    //    '2'      its second
    //    '3'-'9'  that physical filament, named outright
    //    ','      separates perimeter groups (outer, then inner, ...)
    // So "12" is 50/50, "1112" is 3:1, and "12,21" runs the outer perimeter
    // one way round and the inner the other.
    std::string pattern;

    std::string name;             // what the swatch is called
    std::string display_colour;   // predicted blend colour, "#RRGGBB"

    // HOW THIS BLEND WILL BE LOOKED AT. Changes only the predicted swatch
    // colour, never the G-code -- the layers alternate identically whichever
    // is chosen. It matters because the SAME stack of layers mixes by two
    // completely different physics depending on which way light crosses it.
    //
    //   Reflected      Room light bounces off an opaque surface. The eye sees
    //                  two patches of reflected light side by side and averages
    //                  their RADIANCE, so the maths is a mean in linear light.
    //                  Black and white 1:1 reads about #BCBCBC.
    //
    //   AcrossLayers   An LED inside a wall; light exits through the wall
    //                  thickness. Each layer is still its own band -- they sit
    //                  SIDE BY SIDE in your view, they do not stack in the
    //                  light path -- so this is spatial mixing again, merely
    //                  lit instead of reflected. Same arithmetic as Reflected.
    //
    //   ThroughLayers  A flat backlit sign, hollow behind, viewed face on.
    //                  Now the light passes through EVERY layer in series
    //                  before it reaches you, so the stack behaves as a filter
    //                  stack and the transmittances multiply. This is the only
    //                  geometry where the layers genuinely mix optically
    //                  rather than the eye doing it, and the dark component
    //                  dominates brutally: black and white 1:1 goes near-black.
    //                  Kubelka-Munk applies here and nowhere else.
    enum class Lighting { Reflected = 0, AcrossLayers = 1, ThroughLayers = 2 };
    Lighting lighting = Lighting::Reflected;

    // PER BLEND, because one model usually wants both. A deliberately striped
    // shirt is the point of the stripes and should stay at the full layer
    // height; a hat that has to read as one colour wants the finest bands it
    // can get. One switch for the whole object cannot serve both, so the
    // choice belongs to the blend rather than to the tool.
    //
    // It halves the layer height over the Z BAND this blend occupies, across
    // the whole object -- not over the painted area. A printed layer has one
    // height for everything in it, so anything else is impossible, and the
    // name of the control says Z band for that reason.
    bool finer_layers = false;

    bool operator==(const MixedBlend &o) const
        { return components == o.components && pattern == o.pattern
              && lighting == o.lighting && finer_layers == o.finer_layers; }
};

// Even distribution, not blocking. For 1:2, blocking gives A B B and this
// gives B A B -- same ratio, but the minority layer is spread through the
// cycle instead of stacked at one end, which strips less visibly on a wall.
// Classic largest-remainder stepping: every slot, add each weight to its
// accumulator, take the biggest, and subtract the cycle length from it.
std::vector<unsigned int> mixed_cadence_sequence(const std::vector<MixedComponent> &components);

// Expand a pattern string into physical filament ids. `components` supplies
// what '1' and '2' mean. Returns empty if the pattern has no usable steps.
std::vector<unsigned int> mixed_pattern_sequence(const std::string                 &pattern,
                                                 const std::vector<MixedComponent> &components,
                                                 size_t                             group_index = 0);

// Split a pattern on ',' into its perimeter groups.
std::vector<std::string> mixed_pattern_groups(const std::string &pattern);

class MixedFilaments
{
public:
    std::vector<MixedBlend> blends;

    bool   empty() const { return blends.empty(); }
    size_t size()  const { return blends.size(); }

    // ---- the virtual id space -------------------------------------------
    // 1 .. num_physical          real tools
    // num_physical + 1 ...       blends, in order
    static int mixed_index_from_filament_id(unsigned int filament_id, size_t num_physical)
    {
        return (filament_id > num_physical) ? int(filament_id - num_physical - 1) : -1;
    }
    static unsigned int filament_id_from_mixed_index(size_t index, size_t num_physical)
    {
        return (unsigned int)(num_physical + index + 1);
    }

    bool is_mixed(unsigned int filament_id, size_t num_physical) const
    {
        const int i = mixed_index_from_filament_id(filament_id, num_physical);
        return i >= 0 && size_t(i) < blends.size();
    }
    const MixedBlend *find(unsigned int filament_id, size_t num_physical) const
    {
        const int i = mixed_index_from_filament_id(filament_id, num_physical);
        return (i >= 0 && size_t(i) < blends.size()) ? &blends[size_t(i)] : nullptr;
    }

    // ---- THE function ----------------------------------------------------
    // Which real tool does this filament mean on this layer? An ordinary
    // filament is returned untouched, so this is safe to call on everything.
    unsigned int resolve(unsigned int filament_id, size_t num_physical, int layer_index) const;

    // Same, for a given perimeter -- lets the outer and inner walls run
    // different cadences so the seam does not line up into a stripe.
    unsigned int resolve_perimeter(unsigned int filament_id, size_t num_physical,
                                   int layer_index, int perimeter_index) const;

    // Every two-filament blend of `num_physical` tools, in order: for four
    // tools that is 1/2, 1/3, 1/4, 2/3, 2/4, 3/4 -- six blends, which with
    // the four solids makes ten colours out of four.
    static MixedFilaments all_pairs(size_t num_physical);

    // Highest filament id that may be painted, blends included. The painted
    // state clamp has to be given THIS, not the extruder count, or every
    // blend region is wiped to unpainted on load.
    unsigned int max_filament_id(size_t num_physical) const
        { return (unsigned int)(num_physical + blends.size()); }

    // ---- how a blend survives being saved and reopened -------------------
    // One line per blend, stored in the PROJECT config as `mixed_filament_defs`
    // so it travels with the 3MF, next to `filament_map` which solves the
    // neighbouring problem of which filament runs on which extruder.
    //
    //     components ; weights ; pattern ; name
    //     "1,2;1,1;;1/2"            an even blend of filaments 1 and 2
    //     "1,3;1,2;;dark"           one layer of 1 to two of 3
    //     "1,2;1,1;1112;quarter"    an explicit cadence instead of weights
    //     "1,2;1,1;;shade;2"        the same, viewed through the layers
    //     "1,2;1,1;;hat;0;1"        finer layers over this blend's Z band
    //
    // The lighting mode is a fifth field, added after v1.2.0: 0 reflected,
    // 1 lit across the layers, 2 lit through them. Optional in both
    // directions -- a file without it loads as Reflected, a build that
    // predates it ignores the extra field rather than failing the row, and
    // v1.2.1's "1" meaning backlit still reads as a lit mode rather than
    // silently becoming Reflected.
    //
    // Text on purpose. It is legible in a saved project, it diffs, and a
    // person can fix one by hand. Rows that do not parse are DROPPED rather
    // than guessed at, because a wrong recipe prints the wrong colour
    // silently, and one blend missing is a visible failure instead.
    std::vector<std::string> to_config() const;
    static MixedFilaments    from_config(const std::vector<std::string> &rows);
};

// ---- what a blend actually looks like ---------------------------------
// How two filaments alternated READ depends on whether light gets through
// them, and the two cases give wildly different answers:
//
//   OPAQUE, ordinary wall thickness -- what we do. You see the outer surface
//   of alternating opaque layers, the eye averages two patches of reflected
//   light side by side, and spatial mixing averages RADIANCE. So: average in
//   LINEAR light. Black and white 1:1 reads about #BCBCBC.
//
//   TRANSLUCENT, or thin enough to see through -- HueForge territory, and the
//   condition FullSpectrum measured under (0.08 mm sidewalls). Light passes
//   through one layer into the next, the stack behaves like a filter stack,
//   and Kubelka-Munk applies: mix linearly in F(R) = (1-R)^2 / 2R. The dark
//   component dominates heavily. Black and white 1:1 reads about #010101.
//
// Averaging in gamma-encoded sRGB is not a third model, it is just wrong
// arithmetic, and it lands at #808080 -- too dark for the opaque case and far
// too light for the translucent one.
enum class BlendOptics { Opaque, Translucent };

std::string mixed_blend_colour(const MixedBlend             &b,
                               const std::vector<std::string> &filament_hex,
                               BlendOptics                   optics = BlendOptics::Opaque);

// ---- turning painted triangles into Z bands ---------------------------
// Collapse a pile of per-triangle Z spans into the bands they belong to.
//
// Merging on literal overlap is not enough. Paint is rarely a solid sheet of
// triangles -- smart fill and brush strokes leave gaps -- so strict merging
// returns a comb of fragments, and a comb of alternating layer heights is
// visibly worse on the printed part than doing nothing at all.
//
// So spans within `gap` of one another join. One boot becomes one band
// whatever its triangles look like, while the leg between two boots is tens
// of millimetres of nothing and survives as a real gap.
//
// Pure arithmetic on purpose: no mesh, no GUI, no slicer, so it can be tested
// directly instead of by printing something and looking at it.
std::vector<std::pair<double, double>> mixed_cluster_spans(
        std::vector<std::pair<double, double>> spans, double gap);

// ---- building the half-height Z bands --------------------------------
// One place that writes layer_config_ranges, reading BOTH sources:
//   - blends whose finer_layers flag is set, painted in the colour tool
//   - the layer height channel, painted with the Finer layers tool
//
// It has to be one function. Each tool wiping its own ranges and rewriting
// them would delete the other's on every change, because the ranges carry no
// record of which tool made them. Rebuilding everything from both channels
// each time makes that impossible.
//
// Declared here rather than in the GUI because it is pure model work and can
// be tested without opening a window.
struct LayerBandParams {
    double layer_height       = 0.2;
    double first_layer_height = 0.25;  // the grid starts here, not at zero
    size_t num_physical       = 4;
    int    blend_divisor      = 2;     // blends print at layer_height / this
    int    paint_divisor      = 2;     // painted areas likewise

    // Given one, supports are made to follow the object's layer heights
    // whenever a band is written.
    //
    // They cannot be left independent. Inside a 0.1 band the sequence becomes
    // object, object, support at 0.2, object, object -- a layer height change
    // at every support layer, each one a step in volumetric flow needing a
    // park and re-prime. That is a park every two layers for the whole band.
    // Orca already forces the same setting off when a prime tower is enabled,
    // for the same reason.
    DynamicPrintConfig *print_config = nullptr;
};

// Returns how many ranges were written. `mo` is modified in place and its
// cached layer height profile is cleared, or the slicer keeps using the
// profile it already had and never reads the new ranges.
int mixed_rebuild_layer_bands(ModelObject                   &mo,
                              const std::vector<MixedBlend> &blends,
                              const LayerBandParams         &params);

std::string mixed_blend_to_string(const MixedBlend &b);
bool        mixed_blend_from_string(const std::string &row, MixedBlend &out);

} // namespace Slic3r

#endif // slic3r_MixedFilament_hpp_
