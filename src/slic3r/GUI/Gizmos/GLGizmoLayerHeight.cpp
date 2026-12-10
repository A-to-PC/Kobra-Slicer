///|/ Copyright (c) 2026 Jason Manning / A to PC
///|/
///|/ Kobra Slicer is released under the terms of the AGPLv3 or higher
///|/
#include "GLGizmoLayerHeight.hpp"

#include "libslic3r/Model.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/MixedFilament.hpp"

#include "slic3r/GUI/GLCanvas3D.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/GUI_ObjectList.hpp"
#include "slic3r/GUI/ImGuiWrapper.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/format.hpp"
#include "GLGizmoUtils.hpp"

#include <glad/gl.h>

namespace Slic3r::GUI {

GLGizmoLayerHeight::GLGizmoLayerHeight(GLCanvas3D &parent, const std::string &icon_filename, unsigned int sprite_id)
    : GLGizmoPainterBase(parent, icon_filename, sprite_id)
{
}

bool GLGizmoLayerHeight::on_init()
{
    m_shortcut_key = WXK_CONTROL_N;

    m_desc["cursor_size"]  = _L("Brush size");
    m_desc["layer_height"] = _L("Layer height");
    m_desc["remove_all"]   = _L("Erase all");
    m_desc["done"]         = _L("Done");
    return true;
}

std::string GLGizmoLayerHeight::on_get_name() const
{
    return _u8L("Finer layers");
}

PainterGizmoType GLGizmoLayerHeight::get_painter_type() const
{
    return PainterGizmoType::LAYER_HEIGHT;
}

bool GLGizmoLayerHeight::on_is_activable() const
{
    const Selection &selection = m_parent.get_selection();
    return !selection.is_empty() && (selection.is_single_full_instance() || selection.is_any_volume());
}

wxString GLGizmoLayerHeight::handle_snapshot_action_name(bool shift_down, Button /*button_down*/) const
{
    return shift_down ? _L("Remove finer layers") : _L("Paint finer layers");
}

void GLGizmoLayerHeight::on_shutdown()
{
    m_parent.toggle_model_objects_visibility(true);
}

void GLGizmoLayerHeight::render_painter_gizmo()
{
    const Selection &selection = m_parent.get_selection();

    glsafe(::glEnable(GL_BLEND));
    glsafe(::glEnable(GL_DEPTH_TEST));

    render_triangles(selection);

    m_c->object_clipper()->render_cut();
    m_c->instances_hider()->render_cut();
    render_cursor();

    glsafe(::glDisable(GL_BLEND));
}

void GLGizmoLayerHeight::update_model_object()
{
    bool         updated = false;
    ModelObject *mo      = m_c->selection_info()->model_object();
    int          idx     = -1;
    for (ModelVolume *mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;
        ++idx;
        updated |= mv->layer_height_facets.set(*m_triangle_selectors[idx].get());
    }

    if (updated) {
        const ModelObjectPtrs &mos = wxGetApp().model().objects;
        wxGetApp().obj_list()->update_info_items(std::find(mos.begin(), mos.end(), mo) - mos.begin());
        m_parent.post_event(SimpleEvent(EVT_GLCANVAS_SCHEDULE_BACKGROUND_PROCESS));
    }
}

void GLGizmoLayerHeight::update_from_model_object(bool /*first_update*/)
{
    wxBusyCursor wait;

    const ModelObject *mo = m_c->selection_info()->model_object();
    m_triangle_selectors.clear();

    std::vector<ColorRGBA> ebt_colors;
    ebt_colors.push_back(GLVolume::NEUTRAL_COLOR);
    ebt_colors.push_back(TriangleSelectorGUI::enforcers_color);
    ebt_colors.push_back(TriangleSelectorGUI::blockers_color);

    for (const ModelVolume *mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;
        const TriangleMesh *mesh = &mv->mesh();
        m_triangle_selectors.emplace_back(std::make_unique<TriangleSelectorPatch>(*mesh, ebt_colors));
        m_triangle_selectors.back()->deserialize(mv->layer_height_facets.get_data(), false);
        m_triangle_selectors.back()->request_update_render_data();
    }
}

void GLGizmoLayerHeight::on_set_state()
{
    GLGizmoPainterBase::on_set_state();

    // Nothing else in the application knows the painted area moved, so the Z
    // bands have to be recomputed on the way out. Without it you paint a
    // face, slice, and get no finer layers at all -- which looks exactly like
    // the tool not working. The cache has to go too, or the slicer reuses the
    // profile it already had and never reads the new ranges.
    if (get_state() == Off) {
        if (ModelObject *mo = m_c->selection_info() ? m_c->selection_info()->model_object() : nullptr) {
            Slic3r::LayerBandParams p;
            std::vector<Slic3r::MixedBlend> blends;
            if (PresetBundle *pb = wxGetApp().preset_bundle) {
                const DynamicPrintConfig &pc = pb->prints.get_edited_preset().config;
                if (auto *o = pc.option<ConfigOptionFloat>("layer_height"))
                    p.layer_height = o->value;
                if (auto *o = pc.option<ConfigOptionFloat>("initial_layer_print_height"))
                    if (o->value > 0.0) p.first_layer_height = o->value;
                // Blends are rebuilt alongside: one function owns every range
                // it can write, so the two painted channels cannot delete
                // each other's bands.
                if (auto *o = pb->project_config.option<ConfigOptionStrings>("mixed_filament_defs"))
                    blends = Slic3r::MixedFilaments::from_config(o->values).blends;
                p.num_physical = (size_t)wxGetApp().filaments_cnt();
                // Supports have to follow the object through a band here too.
                // This was missed when print_config was added to the params:
                // blends got it, paint did not, and supports stayed at the
                // full layer height under a painted face.
                p.print_config = &pb->prints.get_edited_preset().config;
            }
            p.paint_divisor = m_fraction;
            Slic3r::mixed_rebuild_layer_bands(*mo, blends, p);

            const ModelObjectPtrs &mos = wxGetApp().model().objects;
            const auto it = std::find(mos.begin(), mos.end(), mo);
            if (it != mos.end())
                wxGetApp().plater()->changed_object(int(it - mos.begin()));
        }
        m_parent.post_event(SimpleEvent(EVT_GLCANVAS_FORCE_UPDATE));
    }
}

void GLGizmoLayerHeight::on_render_input_window(float x, float y, float bottom_limit)
{
    if (!m_c->selection_info() || !m_c->selection_info()->model_object())
        return;

    // ---- same frame, position and styling as the other painters ----------
    const float approx_height = m_imgui->scaled(12.5f);
    y = std::min(y, bottom_limit - approx_height);
#if BBS_TOOLBAR_ON_TOP
    GizmoImguiSetNextWIndowPos(x, y, ImGuiCond_Always, 0.0f, 0.0f);
#else
    GizmoImguiSetNextWIndowPos(x, y, ImGuiCond_Always, 1.0f, 0.0f);
#endif

    ImGuiWrapper::push_toolbar_style(m_parent.get_scale());
    const float f_scale = m_parent.get_gizmos_manager().get_layout_scale();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f * f_scale));

    GizmoImguiBegin(get_name(), ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize |
                                ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    const float caption_max   = std::max(m_imgui->calc_text_size(m_desc.at("layer_height")).x,
                                         m_imgui->calc_text_size(m_desc.at("cursor_size")).x)
                              + m_imgui->scaled(1.f);
    const float sliders_width = m_imgui->scaled(7.0f);
    const float max_tip_width = ImGui::GetFontSize() * 20.0f;

    // ---- how fine --------------------------------------------------------
    double lh = 0.2, min_lh = 0.0;
    if (PresetBundle *pb = wxGetApp().preset_bundle) {
        if (auto *o = pb->prints.get_edited_preset().config.option<ConfigOptionFloat>("layer_height"))
            lh = o->value;
        if (auto *o = pb->printers.get_edited_preset().config.option<ConfigOptionFloats>("min_layer_height"))
            for (double v : o->values)
                if (v > 0.0) min_lh = std::max(min_lh, v);
    }
    static const int    divs[]  = { 2, 3, 4 };
    static const char * names[] = { "half", "a third", "a quarter" };
    char        bufs[3][64];
    const char *items[3];
    for (size_t i = 0; i < 3; ++i) {
        snprintf(bufs[i], sizeof(bufs[i]), "%s  (%.3f mm)", names[i], lh / divs[i]);
        items[i] = bufs[i];
    }
    int sel = 0;
    for (size_t i = 0; i < 3; ++i) if (divs[i] == m_fraction) sel = int(i);

    ImGui::AlignTextToFramePadding();
    m_imgui->text(m_desc.at("layer_height"));
    ImGui::SameLine(caption_max);
    ImGui::PushItemWidth(sliders_width);
    if (ImGui::Combo("##lhfrac", &sel, items, 3))
        m_fraction = divs[sel];
    ImGui::PopItemWidth();
    if (ImGui::IsItemHovered())
        m_imgui->tooltip(_L("Painted areas print at this fraction of the layer height. Only half "
                            "divides the layer height exactly; other fractions leave a partial "
                            "layer where the band ends."), max_tip_width);

    // The machine's own floor, stated rather than clamped behind your back.
    const double got = lh / m_fraction;
    if (min_lh > 0.0 && got < min_lh - 1e-9) {
        char w[200];
        snprintf(w, sizeof(w), "%.3f mm is under this printer's minimum of %.3f mm.", got, min_lh);
        m_imgui->warning_text(from_u8(std::string(w)));
    }

    // ---- brush -----------------------------------------------------------
    ImGui::AlignTextToFramePadding();
    m_imgui->text(m_desc.at("cursor_size"));
    ImGui::SameLine(caption_max);
    ImGui::PushItemWidth(sliders_width);
    m_imgui->bbl_slider_float_style("##cursor_radius", &m_cursor_radius,
                                    CursorRadiusMin, CursorRadiusMax, "%.2f", 1.0f, true);
    ImGui::PopItemWidth();

    ImGui::Separator();
    m_imgui->text_wrapped(_L("Paint where the layer lines show. That part prints in thinner "
                             "layers; the colour does not change."), max_tip_width);
    ImGui::Separator();

    const float button_width = m_imgui->calc_button_size(m_desc.at("remove_all")).x;
    if (m_imgui->button(m_desc.at("remove_all"), button_width, 0.f)) {
        wxGetApp().plater()->take_snapshot("Erase all finer layers");
        for (auto &selector : m_triangle_selectors) {
            selector->reset();
            selector->request_update_render_data();
        }
        update_model_object();
        m_parent.set_as_dirty();
    }
    ImGui::SameLine();
    if (m_imgui->button(m_desc.at("done"), button_width, 0.f))
        m_parent.get_gizmos_manager().reset_all_states();

    ImGui::PopStyleVar(1);
    GizmoImguiEnd();
    ImGuiWrapper::pop_toolbar_style();
}

} // namespace Slic3r::GUI
