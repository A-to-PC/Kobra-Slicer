#include "ModelArrange.hpp"

#include <libslic3r/Model.hpp>
#include <libslic3r/Geometry/ConvexHull.hpp>
#include <libslic3r/Print.hpp>
#include <libslic3r/Brim.hpp>
#include <libslic3r/ClipperUtils.hpp>
#include <libslic3r/MaterialType.hpp>
#include <libslic3r/TriangleMeshSlicer.hpp>
#include "MTUtils.hpp"

namespace Slic3r {

arrangement::ArrangePolygons get_arrange_polys(const Model &model, ModelInstancePtrs &instances)
{
    size_t count = 0;
    for (auto obj : model.objects) count += obj->instances.size();

    ArrangePolygons input;
    input.reserve(count);
    instances.clear(); instances.reserve(count);
    ArrangePolygon ap;
    for (ModelObject *mo : model.objects)
        for (ModelInstance *minst : mo->instances) {
            minst->get_arrange_polygon(&ap);
            // ModelInstance::get_arrange_polygon leaves bed_idx at its UNARRANGED
            // default; seed it to bed 0 (as get_instance_arrange_poly does) so the
            // nester treats the item as placeable instead of returning it unplaced.
            ap.bed_idx = 0;
            input.emplace_back(ap);
            instances.emplace_back(minst);
        }

    return input;
}

bool apply_arrange_polys(ArrangePolygons &input, ModelInstancePtrs &instances, VirtualBedFn vfn)
{
    bool ret = true;

    for(size_t i = 0; i < input.size(); ++i) {
        if (input[i].bed_idx != 0) { ret = false; if (vfn) vfn(input[i]); }
        if (input[i].bed_idx >= 0)
            instances[i]->apply_arrange_result(input[i].translation.cast<double>(),
                                               input[i].rotation);
    }

    return ret;
}

Slic3r::arrangement::ArrangePolygon get_arrange_poly(const Model &model)
{
    ArrangePolygon ap;
    Points &apts = ap.poly.contour.points;
    for (const ModelObject *mo : model.objects)
        for (const ModelInstance *minst : mo->instances) {
            ArrangePolygon obj_ap;
            minst->get_arrange_polygon(&obj_ap);
            ap.poly.contour.rotate(obj_ap.rotation);
            ap.poly.contour.translate(obj_ap.translation.x(), obj_ap.translation.y());
            const Points &pts = obj_ap.poly.contour.points;
            std::copy(pts.begin(), pts.end(), std::back_inserter(apts));
        }

    apts = std::move(Geometry::convex_hull(apts).points);
    return ap;
}

void duplicate(Model &model, Slic3r::arrangement::ArrangePolygons &copies, VirtualBedFn vfn)
{
    for (ModelObject *o : model.objects) {
        // make a copy of the pointers in order to avoid recursion when appending their copies
        ModelInstancePtrs instances = o->instances;
        o->instances.clear();
        for (const ModelInstance *i : instances) {
            for (arrangement::ArrangePolygon &ap : copies) {
                if (ap.bed_idx != 0) vfn(ap);
                ModelInstance *instance = o->add_instance(*i);
                Vec2d pos = unscale(ap.translation);
                instance->set_offset(instance->get_offset() + to_3d(pos, 0.));
            }
        }
        o->invalidate_bounding_box();
    }
}

void duplicate_objects(Model &model, size_t copies_num)
{
    for (ModelObject *o : model.objects) {
        // make a copy of the pointers in order to avoid recursion when appending their copies
        ModelInstancePtrs instances = o->instances;
        for (const ModelInstance *i : instances)
            for (size_t k = 2; k <= copies_num; ++ k)
                o->add_instance(*i);
    }
}

// Set up arrange polygon for a ModelInstance and Wipe tower
template<class T>
arrangement::ArrangePolygon get_arrange_poly(T obj, const Slic3r::DynamicPrintConfig& config)
{
    ArrangePolygon ap = obj.get_arrange_polygon(config);
    //BBS: always set bed_idx to 0 to use original transforms with no bed_idx
    //if this object is not arranged, it can keep the original transforms
    //ap.bed_idx        = ap.translation.x() / bed_stride_x(plater);
    ap.bed_idx = 0;
    ap.setter = [obj](const ArrangePolygon& p) {
        if (p.is_arranged()) {
            Vec2d t = p.translation.cast<double>();
            //BBS: change to sudoku-style computation, do it in partplate list
            //t.x() += p.bed_idx * bed_stride(plater);
            //t.x() += col * bed_stride_x(plater);
            //t.y() -= row * bed_stride_y(plater);
            T{ obj }.apply_arrange_result(t, p.rotation, p.itemid);
        }
    };

    return ap;
}

template<>
arrangement::ArrangePolygon get_arrange_poly(ModelInstance* inst, const Slic3r::DynamicPrintConfig& config)
{
    return get_arrange_poly(PtrWrapper{ inst },config);
}

// Kobra Slicer: what an instance puts on the bed on its first layer, in the frame
// ModelInstance::get_arrange_polygon() builds its outline in (its own scale and tilt, no Z rotation,
// no XY offset), plus its height. Sliced halfway up the first layer, as the slicer will.
struct BedFootprint
{
    ExPolygons footprint;
    double     height = 0.;
};
static BedFootprint bed_footprint(const ModelInstance &instance, const DynamicPrintConfig &config)
{
    Vec3d rotation = instance.get_rotation();
    rotation.z()   = 0.;
    Geometry::Transformation t(instance.get_matrix());
    t.set_offset(instance.get_offset().z() * Vec3d::UnitZ());
    t.set_rotation(rotation);

    BedFootprint       out;
    const ModelObject *obj = instance.get_object();
    BoundingBoxf3      bbox;
    for (const ModelVolume *v : obj->volumes)
        if (v->is_model_part())
            bbox.merge(v->mesh().transformed_bounding_box(t.get_matrix() * v->get_matrix()));
    if (!bbox.defined)
        return out;

    double first_layer = 0.2;
    if (config.has("initial_layer_print_height"))
        first_layer = config.opt_float("initial_layer_print_height");
    const float z = float(bbox.min.z() + first_layer / 2.);
    for (const ModelVolume *v : obj->volumes)
        if (v->is_model_part()) {
            MeshSlicingParamsEx params;
            params.trafo = t.get_matrix() * v->get_matrix();
            append(out.footprint, slice_mesh_ex(v->mesh().its, {z}, params).front());
        }
    out.footprint = union_ex(out.footprint);
    out.height    = bbox.size().z();
    return out;
}

// Kobra Slicer: how far an Auto brim will reach out from this footprint (mm), the same way the
// slicer will work it out (Brim.cpp).
static double auto_brim_reach(const BedFootprint &bed, const DynamicPrintConfig &config, const std::vector<int> &extrude_ids)
{
    double adhesion = 1.;
    auto  *filament_types = dynamic_cast<const ConfigOptionStrings *>(config.option("filament_type"));
    if (filament_types != nullptr && !extrude_ids.empty() && extrude_ids.front() >= 1)
        MaterialType::get_adhesion_coefficient(filament_types->get_at(extrude_ids.front() - 1), adhesion);
    return auto_brim_width_for_footprint(bed.footprint, bed.height, adhesion);
}

ArrangePolygon get_instance_arrange_poly(ModelInstance* instance, const Slic3r::DynamicPrintConfig& config)
{
    ArrangePolygon ap = get_arrange_poly(PtrWrapper{ instance }, config);

    //BBS: add temperature information
    if (config.has("curr_bed_type")) {
        ap.bed_temp = 0;
        ap.first_bed_temp = 0;
        BedType curr_bed_type = config.opt_enum<BedType>("curr_bed_type");

        const ConfigOptionInts* bed_opt = config.option<ConfigOptionInts>(get_bed_temp_key(curr_bed_type));
        if (bed_opt != nullptr)
            ap.bed_temp = bed_opt->get_at(ap.extrude_ids.front()-1);

        const ConfigOptionInts* bed_opt_1st_layer = config.option<ConfigOptionInts>(get_bed_temp_1st_layer_key(curr_bed_type));
        if (bed_opt_1st_layer != nullptr)
            ap.first_bed_temp = bed_opt_1st_layer->get_at(ap.extrude_ids.front()-1);
    }

    if (config.has("nozzle_temperature")) //get the print temperature
        ap.print_temp = config.opt_int("nozzle_temperature", ap.extrude_ids.front() - 1);
    if (config.has("nozzle_temperature_initial_layer")) //get the nozzle_temperature_initial_layer
        ap.first_print_temp = config.opt_int("nozzle_temperature_initial_layer", ap.extrude_ids.front() - 1);

    if (config.has("temperature_vitrification")) {
        ap.vitrify_temp = config.opt_int("temperature_vitrification", ap.extrude_ids.front() - 1);
    }

    // get filament temp types
    auto* filament_types_opt = dynamic_cast<const ConfigOptionStrings*>(config.option("filament_type"));
    if (filament_types_opt) {
        std::set<int> filament_temp_types;
        for (auto i : ap.extrude_ids) {
            std::string type_str = filament_types_opt->get_at(i-1);
            int temp_type = Print::get_filament_temp_type(type_str);
            filament_temp_types.insert(temp_type);
        }
        ap.filament_temp_type = Print::get_compatible_filament_type(filament_temp_types);
    }

    // get brim width
    auto obj = instance->get_object();

    // Despite its name this value is the whole first layer allowance: how far anything printed for
    // this object reaches outside its own footprint. Arrange inflates each object by it, so it has
    // to cover every such thing, not just one of them.
    //
    // It used to be a flat 1 mm, or 6/24 mm when support was on, and never once looked at the brim
    // settings, so how far brims overlapped was down to luck. It now follows each part's real brim,
    // and neighbouring brims are packed to a fixed overlap (see the end of this function).
    ap.brim_width = 1.0;

    // Brim. The outward reach is the gap the brim is held off the object plus the brim itself.
    // Every brim type that prints anything measures outward by brim_width: ears are discs of that
    // radius placed on the corners, so they reach exactly as far as a plain outer brim does.
    // Auto works its width out per part from the first layer footprint and the part's height, so the
    // brim_width box (which Auto ignores) is the wrong number here; work the real one out the same way.
    double       brim_reach = 0.;
    BedFootprint bed;
    auto brim_type_ptr = obj->get_config_value<ConfigOptionEnum<BrimType>>(config, "brim_type");
    if (brim_type_ptr != nullptr && brim_type_ptr->value != btNoBrim) {
        bed = bed_footprint(*instance, config);
        if (brim_type_ptr->value == btAutoBrim) {
            brim_reach = auto_brim_reach(bed, config, ap.extrude_ids);
        } else {
            auto brim_width_ptr = obj->get_config_value<ConfigOptionFloat>(config, "brim_width");
            if (brim_width_ptr != nullptr)
                brim_reach = brim_width_ptr->value;
        }
        if (brim_reach > 0.) {
            auto brim_gap_ptr = obj->get_config_value<ConfigOptionFloat>(config, "brim_object_gap");
            if (brim_gap_ptr != nullptr)
                brim_reach += brim_gap_ptr->value;
        }
        ap.brim_width = std::max(ap.brim_width, brim_reach);
    }
    bool has_object_skirt = false;

    // Per object skirt. A skirt drawn around the whole plate does not come between two objects, but
    // a per object one does: it is a loop round each of them, so it has to fit in the gap as well.
    if (config.has("skirt_loops") && config.opt_int("skirt_loops") > 0 &&
        (!config.has("skirt_type") || config.opt_enum<SkirtType>("skirt_type") == stPerObject)) {
        double skirt_reach = 0.;
        if (config.has("skirt_distance"))
            skirt_reach += config.opt_float("skirt_distance");
        if (config.has("initial_layer_line_width") && config.has("nozzle_diameter")) {
            const auto *nd = config.option<ConfigOptionFloats>("nozzle_diameter");
            double max_nozzle = (nd != nullptr && !nd->values.empty())
                                    ? *std::max_element(nd->values.begin(), nd->values.end()) : 0.4;
            skirt_reach += config.get_abs_value("initial_layer_line_width", max_nozzle)
                           * config.opt_int("skirt_loops");
        }
        // A per object skirt is drawn outside the brim, so the two add up rather than overlap.
        ap.brim_width += skirt_reach;
        has_object_skirt = skirt_reach > 0.;
    }

    // Support. For by-layer printing, need to shrink bed a little, so the support won't go outside bed.
    // We set it to 5mm because that's how much a normal support will grow by default.
    // normal support 5mm, other support 22mm, no support 0mm
    auto supp_type_ptr = obj->get_config_value<ConfigOptionBool>(config, "enable_support");
    auto support_type_ptr = obj->get_config_value<ConfigOptionEnum<SupportType>>(config, "support_type");
    // get_config_value returns null for a key the config does not carry. Both of these used to be
    // read straight through, which is fine for the full config every caller is meant to pass and an
    // access violation for any shorter one. Treating absent as "no support" costs nothing, and the
    // crash it prevents is the whole application going down on import.
    if (support_type_ptr != nullptr && supp_type_ptr != nullptr) {
        auto support_type = support_type_ptr->value;
        auto enable_support = supp_type_ptr->getBool();

        if (enable_support && (support_type == stNormalAuto || support_type == stNormal || support_type == stSphere))
            ap.brim_width = std::max(ap.brim_width, 6.0);
        else if (enable_support) {
            ap.brim_width = std::max(ap.brim_width, 24.0); // 2*MAX_BRANCH_RADIUS_FIRST_LAYER
            ap.has_tree_support = true;
        }
    }

    // Kobra Slicer: neighbouring brims are packed to overlap by BRIM_JOIN_OVERLAP, so every brim on
    // the plate prints as one sheet and no part can lift on its own.
    //
    // The outline arrange packs is what the part covers seen from above, and the brim grows from
    // what touches the bed, which can be far smaller: a ball stands on a dot in the middle of its
    // outline. Growing the outline by the brim width therefore set balls a whole ball apart and their
    // brims never met. So the outline packed here is the brim itself, held back by half the overlap,
    // together with the part's own outline plus a small clearance so the parts themselves never meet.
    // Neighbours then pack until their brims overlap, or until the parts are as close as they can go.
    //
    // Only where the brim is the outermost thing on the first layer and goes outward: a per object
    // skirt or support reaching further still needs its own room, an inner only brim has nothing
    // outside to join, and a painted brim only prints where it was painted.
    constexpr double BRIM_JOIN_OVERLAP   = 2.;
    constexpr double PART_CLEARANCE      = 1.; // each side, the gap two parts with no brim get
    const bool       brim_goes_outward   = brim_type_ptr != nullptr && brim_type_ptr->value != btInnerOnly &&
                                           brim_type_ptr->value != btPainted;
    if (brim_goes_outward && brim_reach > 0. && !has_object_skirt && ap.brim_width <= brim_reach + EPSILON &&
        !bed.footprint.empty()) {
        const double held_back = brim_reach - std::min(BRIM_JOIN_OVERLAP, brim_reach) / 2.;
        Polygons     outline   = offset(bed.footprint, float(scaled(held_back)));
        append(outline, offset(ap.poly.contour, float(scaled(PART_CLEARANCE))));
        ap.poly.contour = Geometry::convex_hull(outline);
        ap.poly.holes.clear();
        ap.brim_width = 0.;
    }

    auto size = obj->instance_convex_hull_bounding_box(instance).size();
    ap.height = size.z();
    ap.name = obj->name;
    return ap;
}

} // namespace Slic3r
