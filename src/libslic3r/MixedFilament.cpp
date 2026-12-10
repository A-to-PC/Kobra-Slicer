///|/ Copyright (c) 2026 Jason Manning / A to PC
///|/
///|/ See MixedFilament.hpp for what this is and how the id space works.
///|/
///|/ Kobra Slicer is released under the terms of the AGPLv3 or higher
///|/
#include "MixedFilament.hpp"

#include "Model.hpp"
#include "TriangleSelector.hpp"
#include "PrintConfig.hpp"

#include <algorithm>
#include <map>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Slic3r {

namespace {

// Modulo that stays non-negative for negative layer indices. layer_index is
// -1 before the first layer in Orca's own placeholder vocabulary, so this is
// not hypothetical.
inline int safe_mod(int value, int modulus)
{
    if (modulus <= 0)
        return 0;
    const int m = value % modulus;
    return (m < 0) ? m + modulus : m;
}

} // namespace

std::vector<unsigned int> mixed_cadence_sequence(const std::vector<MixedComponent> &components)
{
    std::vector<unsigned int> out;
    if (components.empty())
        return out;

    int cycle = 0;
    for (const MixedComponent &c : components)
        if (c.filament_id >= 1 && c.weight > 0)
            cycle += c.weight;
    if (cycle <= 0)
        return out;

    // Largest-remainder stepping. Each slot, every component gains its weight;
    // the one most "owed" takes the slot and pays back a full cycle. The
    // result has each component exactly `weight` times, spread as evenly as
    // the integers allow.
    std::vector<int> acc(components.size(), 0);
    out.reserve(size_t(cycle));
    for (int slot = 0; slot < cycle; ++slot) {
        size_t best = components.size();
        int    best_acc = 0;
        for (size_t i = 0; i < components.size(); ++i) {
            if (components[i].filament_id < 1 || components[i].weight <= 0)
                continue;
            acc[i] += components[i].weight;
            if (best == components.size() || acc[i] > best_acc) {
                best = i;
                best_acc = acc[i];
            }
        }
        if (best == components.size())
            break;
        acc[best] -= cycle;
        out.push_back(components[best].filament_id);
    }
    return out;
}

std::vector<std::string> mixed_pattern_groups(const std::string &pattern)
{
    std::vector<std::string> groups;
    std::string current;
    for (const char c : pattern) {
        if (c == ',') {
            if (!current.empty())
                groups.push_back(current);
            current.clear();
            continue;
        }
        // Separators FullSpectrum tolerates, so a hand-typed "1 1 1 2" works.
        if (std::isspace((unsigned char)c) || c == '/' || c == '-' || c == '_' ||
            c == '|' || c == ':' || c == ';')
            continue;
        current.push_back(c);
    }
    if (!current.empty())
        groups.push_back(current);
    return groups;
}

std::vector<unsigned int> mixed_pattern_sequence(const std::string                 &pattern,
                                                 const std::vector<MixedComponent> &components,
                                                 size_t                             group_index)
{
    std::vector<unsigned int> out;
    const std::vector<std::string> groups = mixed_pattern_groups(pattern);
    if (groups.empty())
        return out;

    // Past the last group, reuse the last one -- an outer/inner pattern should
    // keep working on a wall that happens to have five perimeters.
    const std::string &group = groups[std::min(group_index, groups.size() - 1)];

    for (const char c : group) {
        unsigned int id = 0;
        if (c == '1')
            id = components.size() > 0 ? components[0].filament_id : 0;
        else if (c == '2')
            id = components.size() > 1 ? components[1].filament_id : 0;
        else if (c >= '3' && c <= '9')
            id = (unsigned int)(c - '0');
        else
            continue;   // unknown character: skip rather than fail the slice
        if (id >= 1)
            out.push_back(id);
    }
    return out;
}

unsigned int MixedFilaments::resolve(unsigned int filament_id, size_t num_physical, int layer_index) const
{
    return this->resolve_perimeter(filament_id, num_physical, layer_index, 0);
}

unsigned int MixedFilaments::resolve_perimeter(unsigned int filament_id, size_t num_physical,
                                               int layer_index, int perimeter_index) const
{
    const MixedBlend *blend = this->find(filament_id, num_physical);
    if (blend == nullptr)
        return filament_id;     // an ordinary filament, or a blend we do not
                                // have a recipe for -- pass it straight back

    std::vector<unsigned int> sequence;
    if (!blend->pattern.empty())
        sequence = mixed_pattern_sequence(blend->pattern, blend->components,
                                          size_t(std::max(0, perimeter_index)));
    if (sequence.empty())
        sequence = mixed_cadence_sequence(blend->components);

    if (sequence.empty()) {
        // A recipe with nothing usable in it. Fall back to the first real
        // component rather than returning a virtual id that no tool can
        // print, which would be a far worse failure further downstream.
        for (const MixedComponent &c : blend->components)
            if (c.filament_id >= 1 && c.filament_id <= num_physical)
                return c.filament_id;
        return 1;
    }

    const unsigned int resolved = sequence[size_t(safe_mod(layer_index, int(sequence.size())))];
    // Never hand back something the machine has not got.
    return (resolved >= 1 && resolved <= num_physical) ? resolved : sequence[0];
}

MixedFilaments MixedFilaments::all_pairs(size_t num_physical)
{
    MixedFilaments out;
    for (size_t a = 1; a <= num_physical; ++a)
        for (size_t b = a + 1; b <= num_physical; ++b) {
            MixedBlend blend;
            blend.components.push_back(MixedComponent{(unsigned int)a, 1});
            blend.components.push_back(MixedComponent{(unsigned int)b, 1});
            blend.name = std::to_string(a) + "/" + std::to_string(b);
            out.blends.push_back(std::move(blend));
        }
    return out;
}

namespace {

std::vector<std::string> split(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) { out.push_back(cur); cur.clear(); }
        else          { cur.push_back(c); }
    }
    out.push_back(cur);
    return out;
}

std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b-1])) --b;
    return s.substr(a, b - a);
}

} // namespace

namespace {

// Kubelka-Munk remission function and its inverse. Validated against
// FullSpectrum's own worked example: reflectances 0.2 and 0.8 at 60/40 give
// 0.2727, and their doc says "about 0.27". An RGB average would say 0.44.
double km_forward(double R)
{
    R = std::min(std::max(R, 1e-4), 1.0);   // R -> 0 sends F to infinity
    return (1.0 - R) * (1.0 - R) / (2.0 * R);
}
double km_inverse(double F)
{
    F = std::max(F, 0.0);
    return 1.0 + F - std::sqrt(F * F + 2.0 * F);
}
double srgb_to_linear(double c)
{
    return (c <= 0.04045) ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
double linear_to_srgb(double c)
{
    c = std::min(std::max(c, 0.0), 1.0);
    return (c <= 0.0031308) ? c * 12.92 : 1.055 * std::pow(c, 1.0/2.4) - 0.055;
}
bool hex_to_rgb(const std::string &hex, double rgb[3])
{
    std::string h = hex;
    if (!h.empty() && h[0] == '#')
        h = h.substr(1);
    if (h.size() < 6)
        return false;
    for (int i = 0; i < 3; ++i) {
        const std::string byte = h.substr(size_t(i*2), 2);
        for (char c : byte)
            if (!std::isxdigit((unsigned char)c))
                return false;
        rgb[i] = double(std::strtol(byte.c_str(), nullptr, 16)) / 255.0;
    }
    return true;
}

} // namespace

std::string mixed_blend_colour(const MixedBlend               &b,
                               const std::vector<std::string> &filament_hex,
                               BlendOptics                     optics)
{
    double total = 0.0;
    for (const MixedComponent &c : b.components)
        if (c.filament_id >= 1 && c.filament_id <= filament_hex.size() && c.weight > 0)
            total += double(c.weight);
    if (total <= 0.0)
        return "#808080";

    double mix[3] = {0.0, 0.0, 0.0};
    for (const MixedComponent &c : b.components) {
        if (c.filament_id < 1 || c.filament_id > filament_hex.size() || c.weight <= 0)
            continue;
        double rgb[3];
        if (!hex_to_rgb(filament_hex[c.filament_id - 1], rgb))
            return "#808080";
        const double w = double(c.weight) / total;
        for (int i = 0; i < 3; ++i) {
            const double lin = srgb_to_linear(rgb[i]);
            mix[i] += w * (optics == BlendOptics::Translucent ? km_forward(lin) : lin);
        }
    }

    char out[8];
    const int r = int(std::lround(linear_to_srgb(
        optics == BlendOptics::Translucent ? km_inverse(mix[0]) : mix[0]) * 255.0));
    const int g = int(std::lround(linear_to_srgb(
        optics == BlendOptics::Translucent ? km_inverse(mix[1]) : mix[1]) * 255.0));
    const int bl = int(std::lround(linear_to_srgb(
        optics == BlendOptics::Translucent ? km_inverse(mix[2]) : mix[2]) * 255.0));
    std::snprintf(out, sizeof(out), "#%02X%02X%02X", r, g, bl);
    return std::string(out);
}

std::vector<std::pair<double, double>> mixed_cluster_spans(
        std::vector<std::pair<double, double>> spans, double gap)
{
    std::vector<std::pair<double, double>> out;
    if (spans.empty())
        return out;
    if (gap < 0.0)
        gap = 0.0;
    std::sort(spans.begin(), spans.end());
    for (const auto &sp : spans) {
        // Join when this span starts before the current band ends, or within
        // `gap` of it. Note the band's end only ever grows, so a long span
        // followed by a short one nested inside it cannot shorten the band.
        if (!out.empty() && sp.first <= out.back().second + gap)
            out.back().second = std::max(out.back().second, sp.second);
        else
            out.push_back(sp);
    }
    return out;
}


// ---------------------------------------------------------------------------
// Rebuild every half-height Z band on one object, from both painted channels.
// ---------------------------------------------------------------------------
int mixed_rebuild_layer_bands(ModelObject                   &mo,
                              const std::vector<MixedBlend> &blends,
                              const LayerBandParams         &params)
{
    const double lh    = params.layer_height > 0.0 ? params.layer_height : 0.2;
    const double first = params.first_layer_height > 0.0 ? params.first_layer_height : lh;

    // The heights this system can produce. Only these are cleared, so a
    // height range the user added by hand at some other value survives.
    auto ours = [lh](double h) {
        for (int d : {2, 3, 4})
            if (std::abs(h - lh / double(d)) < 1e-6) return true;
        return false;
    };
    for (auto it = mo.layer_config_ranges.begin(); it != mo.layer_config_ranges.end(); ) {
        if (it->second.has("layer_height") && ours(it->second.opt_float("layer_height")))
            it = mo.layer_config_ranges.erase(it);
        else
            ++it;
    }
    // The slicer reads the CACHED profile and only regenerates it from the
    // ranges when that cache is empty, so it has to go or none of this is
    // ever seen.
    mo.layer_height_profile.clear();

    // Selectors are built per model part, modifiers skipped, so the volume
    // list has to be filtered the same way to keep the transforms aligned.
    std::vector<const ModelVolume *> parts;
    for (const ModelVolume *mv : mo.volumes)
        if (mv->is_model_part())
            parts.push_back(mv);

    // Gather spans per divisor: the two channels may ask for different
    // fractions, so they cannot share one list.
    std::map<int, std::vector<std::pair<double, double>>> by_div;

    auto add_spans = [&](const TriangleSelector::TriangleSplittingData &data,
                         const ModelVolume *mv, EnforcerBlockerType state, int divisor) {
        // TriangleSplittingData has no empty(); nothing painted means no
        // triangles were recorded as split.
        if (data.triangles_to_split.empty())
            return;
        TriangleSelector sel(mv->mesh());
        sel.deserialize(data, false);
        const indexed_triangle_set its = sel.get_facets(state);
        if (its.indices.empty())
            return;
        const Transform3d trafo = mv->get_matrix();
        std::vector<double> zc(its.vertices.size());
        for (size_t vi = 0; vi < its.vertices.size(); ++vi)
            zc[vi] = (trafo * its.vertices[vi].cast<double>()).z();
        auto &out = by_div[divisor];
        for (const auto &tri : its.indices) {
            const double a = zc[tri[0]], b = zc[tri[1]], c = zc[tri[2]];
            out.emplace_back(std::min({a, b, c}), std::max({a, b, c}));
        }
    };

    for (const ModelVolume *mv : parts) {
        // 1) blends that asked for finer layers
        for (size_t bi = 0; bi < blends.size(); ++bi)
            if (blends[bi].finer_layers)
                add_spans(mv->mmu_segmentation_facets.get_data(), mv,
                          (EnforcerBlockerType)(params.num_physical + bi + 1),
                          params.blend_divisor);
        // 2) the layer height channel: a plain painted / not painted mask
        add_spans(mv->layer_height_facets.get_data(), mv,
                  EnforcerBlockerType::ENFORCER, params.paint_divisor);
    }

    // layer_config_ranges is keyed from the object's first layer, and
    // ensure_on_bed() levels an object by moving its instance rather than its
    // geometry, so object space keeps whatever min z the mesh was exported at.
    const double base = mo.raw_mesh_bounding_box().min.z();
    // The real boundaries are 0, first, first + lh, first + 2*lh ... not
    // multiples of lh. Snapping to multiples lands mid layer and the slicer
    // fits a partial layer to make up the difference.
    auto snap = [lh, first](double z) {
        if (z <= first * 0.5) return 0.0;
        return first + std::max(0.0, std::round((z - first) / lh)) * lh;
    };

    int added = 0;
    for (auto &kv : by_div) {
        const int    divisor = kv.first;
        const double height  = lh / double(divisor);
        // Two layers of tolerance closes the gaps brush strokes and smart
        // fill leave inside one painted area, and is nowhere near enough to
        // bridge the gap between two separate regions.
        for (const auto &band : mixed_cluster_spans(kv.second, 2.0 * lh)) {
            const double z0 = snap(band.first  - base);
            const double z1 = snap(band.second - base);
            if (z1 - z0 < lh)
                continue;
            ModelConfig &cfg = mo.layer_config_ranges[{z0, z1}];
            cfg.set_key_value("layer_height", new ConfigOptionFloat(height));
            // 0 means do not change filament, and the object list refuses to
            // show a range that has no extruder key at all.
            cfg.set_key_value("extruder", new ConfigOptionInt(0));
            ++added;
        }
    }
    // Supports have to follow the object through a band, or the height
    // changes at every support layer and the extruder is parked twice per
    // 0.2 mm of height.
    if (added > 0 && params.print_config != nullptr)
        if (auto *o = params.print_config->option<ConfigOptionBool>("independent_support_layer_height", true))
            o->value = false;

    return added;
}

std::string mixed_blend_to_string(const MixedBlend &b)
{
    std::string ids, wts;
    for (size_t i = 0; i < b.components.size(); ++i) {
        if (i) { ids += ','; wts += ','; }
        ids += std::to_string(b.components[i].filament_id);
        wts += std::to_string(b.components[i].weight);
    }
    // Written ONLY when it is not the default. A reflected blend serialises
    // exactly as it did in v1.2.0, so upgrading does not rewrite every row in
    // an existing project and a saved file's diff shows only real changes.
    const int lit = (int)b.lighting;
    // The sixth field needs the fifth present to be positionally findable, so
    // when finer layers are on and the lighting is default, "0" is written
    // rather than skipped. Still nothing extra for the common case.
    if (b.finer_layers)
        return ids + ";" + wts + ";" + b.pattern + ";" + b.name
             + ";" + std::to_string(lit) + ";1";
    return ids + ";" + wts + ";" + b.pattern + ";" + b.name
         + (lit != 0 ? ";" + std::to_string(lit) : "");
}

bool mixed_blend_from_string(const std::string &row, MixedBlend &out)
{
    const std::vector<std::string> f = split(row, ';');
    if (f.size() < 2)
        return false;
    const std::vector<std::string> ids = split(trim(f[0]), ',');
    const std::vector<std::string> wts = split(trim(f[1]), ',');
    if (ids.empty() || ids.size() != wts.size())
        return false;

    MixedBlend b;
    for (size_t i = 0; i < ids.size(); ++i) {
        const std::string id = trim(ids[i]), w = trim(wts[i]);
        if (id.empty() || w.empty())
            return false;
        for (char c : id) if (!std::isdigit((unsigned char)c)) return false;
        for (char c : w)  if (!std::isdigit((unsigned char)c)) return false;
        const int fid = std::atoi(id.c_str());
        const int wt  = std::atoi(w.c_str());
        // A component has to name a real filament and own at least one layer.
        // Zero would make it a blend that never prints that colour, which is
        // not a blend; it is a mislabelled solid.
        if (fid < 1 || fid > 64 || wt < 1 || wt > 64)
            return false;
        b.components.push_back(MixedComponent{(unsigned int)fid, wt});
    }
    if (f.size() > 2) b.pattern = trim(f[2]);
    if (f.size() > 3) b.name    = trim(f[3]);
    if (f.size() > 4) {
        const std::string lit = trim(f[4]);
        // "1" was v1.2.1's backlit flag and meant light through the layers,
        // which is now 2. Read it as ThroughLayers so an existing project
        // keeps the prediction it had rather than quietly reverting.
        if (lit == "2" || lit == "1") b.lighting = MixedBlend::Lighting::ThroughLayers;
        else                          b.lighting = MixedBlend::Lighting::Reflected;
    }
    // Sixth field, optional in both directions like the fifth: a file without
    // it loads with finer layers off, and a build predating it ignores the
    // extra field rather than rejecting the whole row.
    if (f.size() > 5)
        b.finer_layers = (trim(f[5]) == "1");
    if (b.name.empty()) {
        for (size_t i = 0; i < b.components.size(); ++i) {
            if (i) b.name += "/";
            b.name += std::to_string(b.components[i].filament_id);
        }
    }
    out = b;
    return true;
}

std::vector<std::string> MixedFilaments::to_config() const
{
    std::vector<std::string> out;
    out.reserve(blends.size());
    for (const MixedBlend &b : blends)
        out.push_back(mixed_blend_to_string(b));
    return out;
}

MixedFilaments MixedFilaments::from_config(const std::vector<std::string> &rows)
{
    MixedFilaments out;
    for (const std::string &r : rows) {
        if (trim(r).empty())
            continue;
        MixedBlend b;
        if (mixed_blend_from_string(r, b))
            out.blends.push_back(std::move(b));
        // else: dropped. See the note in the header -- a blend that is missing
        // shows up as an unpainted region, which someone notices. A blend that
        // was guessed at shows up as the wrong colour, which they may not.
    }
    return out;
}

} // namespace Slic3r
