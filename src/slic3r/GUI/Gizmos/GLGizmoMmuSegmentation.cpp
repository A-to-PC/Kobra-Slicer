#include "GLGizmoMmuSegmentation.hpp"

#include "slic3r/GUI/GLCanvas3D.hpp"
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/ImGuiWrapper.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/BitmapCache.hpp"
#include "slic3r/GUI/format.hpp"
#include "slic3r/GUI/GUI_ObjectList.hpp"
#include "slic3r/GUI/NotificationManager.hpp"
#include "slic3r/GUI/GUI.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/MixedFilament.hpp"
#include <numeric>   // std::gcd, for reducing ratio duplicates
#include "slic3r/Utils/UndoRedo.hpp"
#include "GLGizmoUtils.hpp"


#include <glad/gl.h>

namespace Slic3r::GUI {

static inline void show_notification_extruders_limit_exceeded()
{
    wxGetApp()
        .plater()
        ->get_notification_manager()
        ->push_notification(NotificationType::MmSegmentationExceededExtrudersLimit, NotificationManager::NotificationLevel::PrintInfoNotificationLevel,
                            GUI::format(_L("Filament count exceeds the maximum number that painting tool supports. Only the "
                                           "first %1% filaments will be available in painting tool."), GLGizmoMmuSegmentation::EXTRUDERS_LIMIT));
}

void GLGizmoMmuSegmentation::on_opening()
{
    if (wxGetApp().filaments_cnt() > int(GLGizmoMmuSegmentation::EXTRUDERS_LIMIT))
        show_notification_extruders_limit_exceeded();
}

void GLGizmoMmuSegmentation::on_shutdown()
{
    m_parent.use_slope(false);
    m_parent.toggle_model_objects_visibility(true);
}

std::string GLGizmoMmuSegmentation::on_get_name() const
{
    return _u8L("Color Painting");
}

bool GLGizmoMmuSegmentation::on_is_selectable() const
{
    return (wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() == ptFFF
            && /*wxGetApp().get_mode() != comSimple && */wxGetApp().filaments_cnt() > 1);
}

bool GLGizmoMmuSegmentation::on_is_activable() const
{
    const Selection& selection = m_parent.get_selection();
    return !selection.is_empty() && (selection.is_single_full_instance() || selection.is_any_volume()) && wxGetApp().filaments_cnt() > 1;
}

static std::vector<int> get_extruder_id_for_volumes(const ModelObject &model_object)
{
    std::vector<int> extruders_idx;
    extruders_idx.reserve(model_object.volumes.size());
    for (const ModelVolume *model_volume : model_object.volumes) {
        if (!model_volume->is_model_part())
            continue;

        extruders_idx.emplace_back(model_volume->extruder_id());
    }

    return extruders_idx;
}

// ---- blends, as paintable colours the machine does not physically have ----
//
// A blend is printed by alternating layers between two of the loaded
// filaments, so from this gizmo's point of view it is just another swatch to
// paint with. Rather than teach the gizmo a second kind of thing, the blends
// are APPENDED to m_extruders_colors. Selection, swatch drawing, the shortcut
// keys and the painting path then all work unchanged, because this gizmo was
// already written to handle up to EXTRUDERS_LIMIT (16) of them -- four real
// tools leaves twelve blend slots, and six is all a four-colour machine can
// make in pairs.
std::vector<Slic3r::MixedBlend> GLGizmoMmuSegmentation::project_blends()
{
    const PresetBundle *pb = wxGetApp().preset_bundle;
    if (pb == nullptr)
        return {};
    const ConfigOptionStrings *o =
        pb->project_config.option<ConfigOptionStrings>("mixed_filament_defs");
    if (o == nullptr)
        return {};
    return Slic3r::MixedFilaments::from_config(o->values).blends;
}


// Perceptual distance between two colours, in OKLab. Euclidean distance in RGB
// is useless for this -- it rates a pair of dark colours as far apart as a pair
// of light ones, so "nearest" picks something that plainly is not. OKLab was
// built so that equal distances look equally different.
static float oklab_distance(const ColorRGBA &p, const ColorRGBA &q)
{
    auto lin = [](float c) {
        return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    };
    auto lab = [&](const ColorRGBA &c, float out[3]) {
        const float r = lin(c.r()), g = lin(c.g()), b = lin(c.b());
        const float l = std::cbrt(0.4122214708f*r + 0.5363325363f*g + 0.0514459929f*b);
        const float m = std::cbrt(0.2119034982f*r + 0.6806995451f*g + 0.1073969566f*b);
        const float s = std::cbrt(0.0883024619f*r + 0.2817188376f*g + 0.6299787005f*b);
        out[0] = 0.2104542553f*l + 0.7936177850f*m - 0.0040720468f*s;
        out[1] = 1.9779984951f*l - 2.4285922050f*m + 0.4505937099f*s;
        out[2] = 0.0259040371f*l + 0.7827717662f*m - 0.8086757660f*s;
    };
    float A[3], B[3];
    lab(p, A); lab(q, B);
    const float d0 = A[0]-B[0], d1 = A[1]-B[1], d2 = A[2]-B[2];
    return std::sqrt(d0*d0 + d1*d1 + d2*d2);
}

// What a blend LOOKS like. Not a naive mean -- see MixedFilament.hpp. Two
// opaque filaments alternated are mixed SPATIALLY, so the eye averages
// radiance and the maths has to happen in linear light. Averaging the sRGB
// numbers straight gives #808080 for black and white when the part reads
// nearer #BCBCBC.
//
// A BACKLIT blend is a different problem entirely. Light goes through the
// layers instead of bouncing off them, so the stack behaves as a filter
// stack rather than as patches side by side, and Kubelka-Munk is the right
// model -- the dark component dominates and black/white 1:1 goes near-black.
// Same G-code either way; only the prediction changes.
ColorRGBA GLGizmoMmuSegmentation::blend_preview_color(const Slic3r::MixedBlend &b,
                                                      const std::vector<ColorRGBA> &physical)
{
    std::vector<std::string> hex;
    hex.reserve(physical.size());
    for (const ColorRGBA &c : physical)
        hex.push_back(encode_color(c));
    const std::string out = Slic3r::mixed_blend_colour(b, hex,
        b.lighting == Slic3r::MixedBlend::Lighting::ThroughLayers
            ? Slic3r::BlendOptics::Translucent : Slic3r::BlendOptics::Opaque);
    ColorRGBA rgba = decode_color_to_float_array(out);
    rgba.a(1.0f);
    return rgba;
}

void GLGizmoMmuSegmentation::init_extruders_data()
{
    m_extruders_colors      = wxGetApp().plater()->get_extruders_colors();
    const std::vector<ColorRGBA> physical = m_extruders_colors;
    m_blend_count = 0;
    for (const Slic3r::MixedBlend &b : project_blends()) {
        if (m_extruders_colors.size() >= GLGizmoMmuSegmentation::EXTRUDERS_LIMIT)
            break;   // 16 painted states is the hard ceiling, blends included
        m_extruders_colors.push_back(blend_preview_color(b, physical));
        ++m_blend_count;
    }
    m_selected_extruder_idx = 0;

    // keep remap table consistent with current extruder count
    m_extruder_remap.resize(m_extruders_colors.size());
    for (size_t i = 0; i < m_extruder_remap.size(); ++i)
        m_extruder_remap[i] = i;
}

bool GLGizmoMmuSegmentation::on_init()
{
    // BBS
    m_shortcut_key = WXK_CONTROL_N;

    const wxString ctrl  = GUI::shortkey_ctrl_prefix();
    const wxString alt   = GUI::shortkey_alt_prefix();
    const wxString shift = GUI::shortkey_shift_prefix();

    m_desc["clipping_of_view"] = _L("Section view");
    m_desc["reset_direction"]  = _L("Reset direction");
    m_desc["cursor_size"]      = _L("Brush size");
    m_desc["cursor_type"]      = _L("Brush shape");
    m_desc["paint"]            = _L("Paint");
    m_desc["erase"]            = _L("Erase");
    m_desc["shortcut_key"]     = _L("Choose filament");
    m_desc["edge_detection"]   = _L("Edge detection");
    m_desc["gap_area"]         = _L("Gap area");
    m_desc["perform"]          = _L("Perform");
    m_desc["remove_all"]       = _L("Erase all");
    m_desc["circle"]           = _L("Circle");
    m_desc["sphere"]           = _L("Sphere");
    m_desc["pointer"]          = _L("Triangles");
    m_desc["filaments"]        = _L("Filaments");
    m_desc["tool_type"]        = _L("Tool type");
    m_desc["tool_brush"]       = _L("Brush");
    m_desc["tool_smart_fill"]  = _L("Smart fill");
    m_desc["tool_bucket_fill"] = _L("Bucket fill");
    m_desc["smart_fill_angle"] = _L("Smart fill angle");
    m_desc["height_range"]     = _L("Height range");
    m_desc["toggle_wireframe"] = _L("Toggle Wireframe");
    m_desc["perform_remap"]    = _u8L("Remap filaments");
    m_desc["remap"]            = _L("Remap");
    m_desc["remap_reset"]      = _L("Reset");

    std::pair<wxString, wxString> paint_shortcut            = {_L("Left mouse button"),         m_desc["paint"]};
    std::pair<wxString, wxString> erase_shortcut            = {shift + _L("Left mouse button"), m_desc["erase"]};
    std::pair<wxString, wxString> clipping_shortcut         = {alt + _L("Mouse wheel"),         m_desc["clipping_of_view"]};
    std::pair<wxString, wxString> toggle_wireframe_shortcut = {alt + shift + _L("Enter"),       m_desc["toggle_wireframe"]};

    m_shortcuts_brush = {
        paint_shortcut,
        erase_shortcut,
        {ctrl + _L("Mouse wheel"), m_desc["cursor_size"]},
        clipping_shortcut,
        toggle_wireframe_shortcut
    };

    m_shortcuts_bucket_fill = {
        paint_shortcut,
        erase_shortcut,
        {ctrl + _L("Mouse wheel"), m_desc["smart_fill_angle"]},
        clipping_shortcut,
        toggle_wireframe_shortcut
    };

    m_shortcuts_gap_fill = {
        {ctrl + _L("Mouse wheel"), m_desc["gap_area"]},
        toggle_wireframe_shortcut
    };

    init_extruders_data();

    return true;
}

GLGizmoMmuSegmentation::GLGizmoMmuSegmentation(GLCanvas3D& parent, const std::string& icon_filename, unsigned int sprite_id)
    : GLGizmoPainterBase(parent, icon_filename, sprite_id), m_current_tool(ImGui::CircleButtonIcon)
{
}

void GLGizmoMmuSegmentation::render_painter_gizmo()
{
    const Selection& selection = m_parent.get_selection();

    glsafe(::glEnable(GL_BLEND));
    glsafe(::glEnable(GL_DEPTH_TEST));

    render_triangles(selection);

    m_c->object_clipper()->render_cut();
    m_c->instances_hider()->render_cut();
    render_cursor();

    glsafe(::glDisable(GL_BLEND));
}

void GLGizmoMmuSegmentation::data_changed(bool is_serializing)
{
    GLGizmoPainterBase::data_changed(is_serializing);
    if (m_state != On || wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() != ptFFF || wxGetApp().extruders_edited_cnt() <= 1)
        return;

    ModelObject* model_object = m_c->selection_info()->model_object();
    int prev_extruders_count = int(m_extruders_colors.size());
    // Count blends on both sides of this test. Comparing against filaments_cnt()
    // alone would see the appended blend swatches as a mismatch and reinitialise
    // the gizmo every single frame.
    const int want_count = wxGetApp().filaments_cnt() + int(project_blends().size());
    if (prev_extruders_count != want_count) {
        if (wxGetApp().filaments_cnt() > int(GLGizmoMmuSegmentation::EXTRUDERS_LIMIT))
            show_notification_extruders_limit_exceeded();

        this->init_extruders_data();
        // Reinitialize triangle selectors because of change of extruder count need also change the size of GLIndexedVertexArray
        if (prev_extruders_count != want_count)
            this->init_model_triangle_selectors();
    } else if (wxGetApp().plater()->get_extruders_colors().size() + m_blend_count
               != m_extruders_colors.size()) {
        this->init_extruders_data();
        this->update_triangle_selectors_colors();
    }
    else if (model_object != nullptr && get_extruder_id_for_volumes(*model_object) != m_volumes_extruder_idxs) {
        this->init_model_triangle_selectors();
    }
}

// BBS
bool GLGizmoMmuSegmentation::on_number_key_down(int number)
{
    int extruder_idx = number - 1;
    if (extruder_idx < m_extruders_colors.size() && extruder_idx >= 0)
        m_selected_extruder_idx = extruder_idx;

    return true;
}

bool GLGizmoMmuSegmentation::on_key_down_select_tool_type(int keyCode) {
    switch (keyCode)
    {
    case 'F':
        m_current_tool = ImGui::FillButtonIcon;
        break;
    case 'T':
        m_current_tool = ImGui::TriangleButtonIcon;
        break;
    case 'S':
        m_current_tool = ImGui::SphereButtonIcon;
        break;
    case 'C':
        m_current_tool = ImGui::CircleButtonIcon;
        break;
    case 'H':
        m_current_tool = ImGui::HeightRangeIcon;
        break;
    case 'G':
        m_current_tool = ImGui::GapFillIcon;
        break;
    default:
        return false;
        break;
    }
    return true;
}

static void render_extruders_combo(const std::string& label,
                                   const std::vector<std::string>& extruders,
                                   const std::vector<ColorRGBA>& extruders_colors,
                                   size_t& selection_idx)
{
    assert(!extruders_colors.empty());
    assert(extruders_colors.size() == extruders_colors.size());

    size_t selection_out = selection_idx;
    // It is necessary to use BeginGroup(). Otherwise, when using SameLine() is called, then other items will be drawn inside the combobox.
    ImGui::BeginGroup();
    ImVec2 combo_pos = ImGui::GetCursorScreenPos();
    if (ImGui::BeginCombo(label.c_str(), "")) {
        for (size_t extruder_idx = 0; extruder_idx < std::min(extruders.size(), GLGizmoMmuSegmentation::EXTRUDERS_LIMIT); ++extruder_idx) {
            ImGui::PushID(int(extruder_idx));
            ImVec2 start_position = ImGui::GetCursorScreenPos();

            if (ImGui::Selectable("", extruder_idx == selection_idx))
                selection_out = extruder_idx;

            ImGui::SameLine();
            ImGuiStyle &style  = ImGui::GetStyle();
            float       height = ImGui::GetTextLineHeight();
            ImGui::GetWindowDrawList()->AddRectFilled(start_position, ImVec2(start_position.x + height + height / 2, start_position.y + height), ImGuiWrapper::to_ImU32(extruders_colors[extruder_idx]));
            ImGui::GetWindowDrawList()->AddRect(start_position, ImVec2(start_position.x + height + height / 2, start_position.y + height), IM_COL32_BLACK);

            ImGui::SetCursorScreenPos(ImVec2(start_position.x + height + height / 2 + style.FramePadding.x, start_position.y));
            ImGui::Text("%s", extruders[extruder_idx].c_str());
            ImGui::PopID();
        }

        ImGui::EndCombo();
    }

    ImVec2      backup_pos = ImGui::GetCursorScreenPos();
    ImGuiStyle &style      = ImGui::GetStyle();

    ImGui::SetCursorScreenPos(ImVec2(combo_pos.x + style.FramePadding.x, combo_pos.y + style.FramePadding.y));
    ImVec2 p      = ImGui::GetCursorScreenPos();
    float  height = ImGui::GetTextLineHeight();

    ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + height + height / 2, p.y + height), ImGuiWrapper::to_ImU32(extruders_colors[selection_idx]));
    ImGui::GetWindowDrawList()->AddRect(p, ImVec2(p.x + height + height / 2, p.y + height), IM_COL32_BLACK);

    ImGui::SetCursorScreenPos(ImVec2(p.x + height + height / 2 + style.FramePadding.x, p.y));
    ImGui::Text("%s", extruders[selection_out].c_str());
    ImGui::SetCursorScreenPos(backup_pos);
    ImGui::EndGroup();

    selection_idx = selection_out;
}

void GLGizmoMmuSegmentation::render_tooltip_button(float x, float y)
{
    auto get_shortcuts = [this]() -> std::vector<std::pair<wxString, wxString>> {
        switch (m_tool_type) {
        case ToolType::BRUSH: return m_shortcuts_brush;

        case ToolType::BUCKET_FILL:
        case ToolType::SMART_FILL: return m_shortcuts_bucket_fill;

        case ToolType::GAP_FILL: return m_shortcuts_gap_fill;

        default: return {};
        }
    };

    GLGizmoUtils::render_tooltip_button(m_imgui, m_parent, get_shortcuts(), x, y);
}

// ORCA
bool GLGizmoMmuSegmentation::draw_color_button(int idx, std::string id_str, const ColorRGBA& color, ColorRGBA& map_color, bool active, float scale, bool show_index)
{
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    // ImGui paints everything BEFORE "###" and uses what follows as the id. The
    // filament swatches pass the filament number as idx and want it shown; a
    // caller using idx only to stay unique must not, or the raw id ends up
    // painted on the swatch.
    std::string label_id  = show_index ? std::to_string(idx) + id_str + std::to_string(idx)
                                       : id_str + std::to_string(idx);
    ImVec2      pos       = ImGui::GetCursorScreenPos();
    ImVec2      size      = ImVec2(27.f * scale, 27.f * scale);
    ImVec4      color_vec = ImGuiWrapper::to_ImVec4(color);
    ImU32       br_color  = ImGui::ColorConvertFloat4ToU32(active ? ImGuiWrapper::COL_ORCA : m_is_dark_mode ? ImVec4(.35f, .35f, .35f, 1) : ImVec4(.85f, .85f, .85f, 1));
    bool        dark_tone = (0.299f * color.r() + 0.587f * color.g() + 0.114f * color.b()) < 0.51f; // matching values used by wxWidgets with clr.GetLuminance() < 0.51

    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding  , 7.f * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding   , ImVec2(0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text         , dark_tone ? ImVec4(1,1,1,1) : ImVec4(0,0,0,1));
    ImGui::PushStyleColor(ImGuiCol_Button       , color_vec);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, color_vec);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive , color_vec);
    bool clicked = ImGui::Button(label_id.c_str(), size);
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(4);

    auto drawBorder = [&](float d, float r, float t, ImU32 col) {
        draw_list->AddRect({pos.x + d * scale, pos.y + d * scale}, {pos.x + size.x - d * scale , pos.y + size.y - d * scale}, col, r * scale, 0, t * scale);
    };
    drawBorder(1.5f, 3.f, 4.f, ImGui::ColorConvertFloat4ToU32(ImGui::GetStyleColorVec4(ImGuiCol_WindowBg)));
    if(active)
        drawBorder(.5f, 4.f , 2.f, br_color);
    else
        drawBorder(3.f, 2.5f, 1.f, br_color);

    if (color != map_color){ // show mapped color as bubble if mapped
        ImVec2 center = {pos.x + size.x - 3.f * scale, pos.y + 3.f * scale};
        draw_list->AddCircleFilled(center, 6.f * scale, br_color, 16); // outer border for better visibility
        draw_list->AddCircleFilled(center, 5.f * scale, ImGuiWrapper::to_ImU32(map_color), 16);
    }

    return clicked;
};

void GLGizmoMmuSegmentation::on_render_input_window(float x, float y, float bottom_limit)
{
    if (!m_c->selection_info()->model_object()) return;

    float  scale       = m_parent.get_scale();
    #ifdef WIN32
        int dpi = get_dpi_for_window(wxGetApp().GetTopWindow());
        scale *= (float) dpi / (float) DPI_DEFAULT;
    #endif // WIN32

    const float approx_height = m_imgui->scaled(22.0f);
    y = std::min(y, bottom_limit - approx_height);
    GizmoImguiSetNextWIndowPos(x, y, ImGuiCond_Always);

    wchar_t old_tool = m_current_tool;

    // BBS
    ImGuiWrapper::push_toolbar_style(m_parent.get_scale());
    float f_scale = m_parent.get_gizmos_manager().get_layout_scale();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f * f_scale));

    GizmoImguiBegin(get_name(), ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    // First calculate width of all the texts that are could possibly be shown. We will decide set the dialog width based on that:
    const float space_size = m_imgui->get_style_scaling() * 8;
    const float clipping_slider_left  = std::max(m_imgui->calc_text_size(m_desc.at("clipping_of_view")).x + m_imgui->scaled(1.5f),
        m_imgui->calc_text_size(m_desc.at("reset_direction")).x + m_imgui->scaled(1.5f) + ImGui::GetStyle().FramePadding.x * 2);
    const float cursor_slider_left = m_imgui->calc_text_size(m_desc.at("cursor_size")).x + m_imgui->scaled(1.5f);
    const float smart_fill_slider_left = m_imgui->calc_text_size(m_desc.at("smart_fill_angle")).x + m_imgui->scaled(1.5f);
    const float edge_detect_slider_left = m_imgui->calc_text_size(m_desc.at("edge_detection")).x + m_imgui->scaled(1.f);
    const float gap_area_slider_left = m_imgui->calc_text_size(m_desc.at("gap_area")).x + m_imgui->scaled(1.5f) + space_size;
    const float height_range_slider_left = m_imgui->calc_text_size(m_desc.at("height_range")).x + m_imgui->scaled(2.f);

    const float filter_btn_width = m_imgui->calc_text_size(m_desc.at("perform")).x + m_imgui->scaled(1.f);
    const float remap_btn_width = m_imgui->calc_text_size(m_desc.at("perform_remap")).x + m_imgui->scaled(1.f);
    const float buttons_width = filter_btn_width + remap_btn_width + m_imgui->scaled(2.f);
    const float minimal_slider_width = m_imgui->scaled(4.f);
    const float color_button_width = m_imgui->calc_text_size(std::string_view{""}).x + m_imgui->scaled(1.75f);

    float caption_max = 0.f;
    float total_text_max = 0.f;
    for (const auto &t : std::array<std::string, 6>{"paint", "erase", "cursor_size", "smart_fill_angle", "height_range", "clipping_of_view"}) {
        caption_max = std::max(caption_max, m_imgui->calc_text_size(m_desc[t + "_caption"]).x);
        total_text_max = std::max(total_text_max, m_imgui->calc_text_size(m_desc[t]).x);
    }
    total_text_max += caption_max + m_imgui->scaled(1.f);
    caption_max += m_imgui->scaled(1.f);

    const float circle_max_width = std::max(clipping_slider_left,cursor_slider_left);
    const float height_max_width = std::max(clipping_slider_left,height_range_slider_left);
    const float sliders_left_width = std::max(smart_fill_slider_left,
                                         std::max(cursor_slider_left, std::max(edge_detect_slider_left, std::max(gap_area_slider_left, std::max(height_range_slider_left,
                                                                                                                                              clipping_slider_left))))) + space_size;
    const float slider_icon_width = m_imgui->get_slider_icon_size().x;
    float window_width = minimal_slider_width + sliders_left_width + slider_icon_width;
    const int max_filament_items_per_line = 8;
    const float empty_button_width = m_imgui->calc_button_size("").x;
    const float filament_item_width = empty_button_width + m_imgui->scaled(1.5f);

    window_width = std::max(window_width, total_text_max);
    window_width = std::max(window_width, buttons_width);
    window_width = std::max(window_width, max_filament_items_per_line * filament_item_width + +m_imgui->scaled(0.5f));

    const float sliders_width = m_imgui->scaled(7.0f);
    const float drag_left_width = ImGui::GetStyle().WindowPadding.x + sliders_width - space_size;

    const float max_tooltip_width = ImGui::GetFontSize() * 20.0f;

    m_imgui->text(m_desc.at("filaments"));

    size_t n_extruder_colors = std::min((size_t)EnforcerBlockerType::ExtruderMax, m_extruders_colors.size());
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(7.f * scale, 7.f * scale));
    ImGui::PushStyleVar(ImGuiStyleVar_IndentSpacing, 0); // removes extra space on tree node indentation
    for (int extruder_idx = 0; extruder_idx < n_extruder_colors; extruder_idx++) {

        if (extruder_idx % max_filament_items_per_line != 0)
            ImGui::SameLine();

        if (draw_color_button(
            extruder_idx + 1,                        // idx
            "###extruder_color_",                    // button_id
            m_extruders_colors[extruder_idx],        // color
            m_extruders_colors[extruder_idx],        // mapped_color (not used in here)
            m_selected_extruder_idx == extruder_idx, // is_active
            scale
        )){
            m_selected_extruder_idx = extruder_idx;
        }

        if (extruder_idx < 16 && ImGui::IsItemHovered()) {
            const size_t n_real = m_extruders_colors.size() - m_blend_count;
            if (size_t(extruder_idx) >= n_real) {
                const std::vector<Slic3r::MixedBlend> bl = project_blends();
                const size_t bi = size_t(extruder_idx) - n_real;
                if (bi < bl.size())
                    m_imgui->tooltip(_L("Blend ") + from_u8(bl[bi].name) + " — " +
                                     _L("alternating layers"), max_tooltip_width);
            } else {
                m_imgui->tooltip(_L("Shortcut Key ") + std::to_string(extruder_idx + 1),
                                 max_tooltip_width);
            }
        }
    }

    // ---- MIX: two slots you fill, then press Mix -----------------------
    //
    // Click the first box, pick a filament. Click the second, pick another.
    // The swatch between them shows the colour you will get. Press Mix.
    //
    // It began as two number boxes, which was wrong twice over: they did not
    // follow what you had selected, so you could choose two swatches, press
    // Mix and get a different pair; and typing a slot number is the wrong
    // question when what you are choosing is a colour. A grid of every pair
    // was the next attempt -- fine for four filaments, six buttons, but this
    // slicer goes to sixteen and that is a hundred and twenty.
    {
        const size_t n_real = m_extruders_colors.size() - m_blend_count;
        const std::vector<ColorRGBA> physical(
            m_extruders_colors.begin(), m_extruders_colors.begin() + n_real);
        const std::vector<Slic3r::MixedBlend> have = project_blends();

        if (m_mix_a > int(n_real)) m_mix_a = 0;
        if (m_mix_b > int(n_real)) m_mix_b = 0;

        if (n_real >= 2) {
            ImGui::Separator();
            m_imgui->text(_L("Mix two filaments"));

            // A BLEND IS ONLY CHEAP ON A MACHINE WITH A NOZZLE PER COLOUR.
            // On a single-nozzle multi-material printer -- which is what the
            // Kobra 3 Max with an ACE Pro is, and that is most of this fork's
            // users -- every layer alternation is a real filament change
            // through the one nozzle, and each one flushes. A 477 layer print
            // meant about 240 of them. On four toolheads that cost three
            // minutes. Here it is hundreds of grams of purge and hours of
            // time. The feature still works and is left available, because it
            // is the user's filament; but nobody should find that out
            // afterwards.
            bool semm = false;
            if (const PresetBundle *pb = wxGetApp().preset_bundle)
                if (const ConfigOptionBool *o = pb->printers.get_edited_preset()
                        .config.option<ConfigOptionBool>("single_extruder_multi_material"))
                    semm = o->value;
            if (semm) {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.62f, 0.23f, 1.0f));
                m_imgui->text(_L("This printer feeds every colour through one nozzle."));
                m_imgui->text(_L("A blend changes filament on every layer, and each change purges."));
                ImGui::PopStyleColor();
            }

            const ColorRGBA empty(0.22f, 0.22f, 0.24f, 1.f);
            for (int which = 0; which < 2; ++which) {
                int &slot = (which == 0) ? m_mix_a : m_mix_b;
                if (which) ImGui::SameLine();
                ColorRGBA sw = (slot >= 1) ? physical[slot - 1] : empty;
                const std::string bid = (which == 0) ? "###mix_slot_a" : "###mix_slot_b";
                if (draw_color_button(300 + which, bid, sw, sw, false, scale, false))
                    ImGui::OpenPopup(which == 0 ? "mix_pick_a" : "mix_pick_b");
                if (ImGui::IsItemHovered())
                    m_imgui->tooltip(slot >= 1
                        ? from_u8((_u8L("Filament ") + std::to_string(slot)))
                        : _L("Click and choose a filament"), max_tooltip_width);

                if (ImGui::BeginPopup(which == 0 ? "mix_pick_a" : "mix_pick_b")) {
                    for (size_t f = 1; f <= n_real; ++f) {
                        if (f > 1) ImGui::SameLine();
                        const std::string pid = "###mixpick_" + std::to_string(which)
                                              + "_" + std::to_string(f);
                        // draw_color_button takes its 4th argument by
                        // non-const reference, so it needs its own copy
                        ColorRGBA pc = physical[f-1];
                        if (draw_color_button(int(f), pid,
                                              pc, pc, slot == int(f), scale)) {
                            slot = int(f);
                            ImGui::CloseCurrentPopup();
                        }
                        if (ImGui::IsItemHovered())
                            m_imgui->tooltip(from_u8(_u8L("Filament ") + std::to_string(f)),
                                             max_tooltip_width);
                    }
                    ImGui::EndPopup();
                }
            }

            // the result, so you are never guessing what you are about to make
            const bool picked = m_mix_a >= 1 && m_mix_b >= 1;
            const bool same   = picked && m_mix_a == m_mix_b;
            // ---- SHADE -------------------------------------------------
            // One slider instead of ten radio buttons. Its stops are every
            // DISTINCT ratio from 1:5 to 5:1 -- 19 of them, because 2:2 is
            // 1:1 and 2:4 is 1:2 and a duplicate stop would do nothing.
            //
            // They are sorted by the lightness the pair actually produces,
            // not by arithmetic, so dragging right always gets lighter
            // whichever two filaments are loaded. You pick a shade and the
            // ratio follows; the ratio is a label, not something to work out.
            //
            // The stops are NOT evenly spaced in colour, and that is the
            // truth rather than a flaw: 3:2, 4:3 and 5:4 land within a few
            // levels of each other on black and white. The swatch shows it.
            if (picked && !same) {
                std::vector<std::pair<int,int>> order;
                for (int a = 1; a <= 5; ++a)
                    for (int b = 1; b <= 5; ++b) {
                        const int g = std::gcd(a, b);
                        const std::pair<int,int> r{a / g, b / g};
                        if (std::find(order.begin(), order.end(), r) == order.end())
                            order.push_back(r);
                    }
                auto shade_of = [&](const std::pair<int,int> &r) {
                    Slic3r::MixedBlend t;
                    t.components.push_back(Slic3r::MixedComponent{(unsigned int)m_mix_a, r.first});
                    t.components.push_back(Slic3r::MixedComponent{(unsigned int)m_mix_b, r.second});
                    t.lighting = m_mix_lighting;
                    const ColorRGBA c = blend_preview_color(t, physical);
                    // perceived lightness, so the order matches the eye
                    return 0.2126f * c.r() + 0.7152f * c.g() + 0.0722f * c.b();
                };
                std::stable_sort(order.begin(), order.end(),
                    [&](const std::pair<int,int> &A, const std::pair<int,int> &B) {
                        return shade_of(A) < shade_of(B);
                    });

                int idx = 0;
                for (size_t k = 0; k < order.size(); ++k)
                    if (order[k].first == m_mix_wa && order[k].second == m_mix_wb) { idx = int(k); break; }

                ImGui::AlignTextToFramePadding();
                m_imgui->text(_L("Shade"));
                ImGui::SameLine();
                ImGui::PushItemWidth(170.f * scale);
                const std::string lab = std::to_string(order[idx].first) + ":"
                                      + std::to_string(order[idx].second);
                if (ImGui::SliderInt("###mix_shade", &idx, 0, int(order.size()) - 1, lab.c_str())) {
                    idx = std::max(0, std::min(idx, int(order.size()) - 1));
                    m_mix_wa = order[idx].first;
                    m_mix_wb = order[idx].second;
                }
                ImGui::PopItemWidth();
                if (ImGui::IsItemHovered())
                    m_imgui->tooltip(_L("Drag for a lighter or darker shade of the same two "
                                        "filaments. The label is the layer ratio it works out to."),
                                     max_tooltip_width);
            }

            // Built AFTER the slider so the swatch shows the shade chosen on
            // THIS frame. Built before it, the preview lagged one frame behind
            // the drag.
            Slic3r::MixedBlend probe;
            if (picked) {
                probe.components.push_back(
                    Slic3r::MixedComponent{(unsigned int)m_mix_a, std::max(1, m_mix_wa)});
                probe.components.push_back(
                    Slic3r::MixedComponent{(unsigned int)m_mix_b, std::max(1, m_mix_wb)});
                probe.lighting = m_mix_lighting;
            }
            m_imgui->text("=");
            ImGui::SameLine();
            ColorRGBA result = (picked && !same) ? blend_preview_color(probe, physical) : empty;
            draw_color_button(302, "###mix_result", result, result, false, scale, false);
            if (ImGui::IsItemHovered())
                m_imgui->tooltip(picked && !same
                    ? _L("The colour these two will make")
                    : _L("Pick two different filaments"), max_tooltip_width);

            bool dupe = false;
            if (picked && !same)
                for (const Slic3r::MixedBlend &x : have)
                    if (x.components.size() == 2) {
                        const int p = int(x.components[0].filament_id);
                        const int q = int(x.components[1].filament_id);
                        const int pw = x.components[0].weight;
                        const int qw = x.components[1].weight;
                        // 2/4 at 1:1 and 2/4 at 1:3 are two different greys,
                        // so the ratio is part of what makes a blend unique
                        if (x.lighting == m_mix_lighting &&
                            ((p == m_mix_a && q == m_mix_b && pw == m_mix_wa && qw == m_mix_wb) ||
                             (p == m_mix_b && q == m_mix_a && pw == m_mix_wb && qw == m_mix_wa)))
                            dupe = true;
                    }
            const bool room = m_extruders_colors.size() < GLGizmoMmuSegmentation::EXTRUDERS_LIMIT;
            const bool can  = picked && !same && !dupe && room;

            ImGui::SameLine();
            if (m_imgui->button(_L("Mix"), 0.f, !can) && can) {
                PresetBundle *pb = wxGetApp().preset_bundle;
                if (pb != nullptr) {
                    Slic3r::MixedBlend nb = probe;
                    nb.name = std::to_string(m_mix_a) + "/" + std::to_string(m_mix_b);
                    if (m_mix_wa != 1 || m_mix_wb != 1)
                        nb.name += " " + std::to_string(m_mix_wa) + ":" + std::to_string(m_mix_wb);
                    if (m_mix_lighting == Slic3r::MixedBlend::Lighting::AcrossLayers)
                        nb.name += " lit~";
                    else if (m_mix_lighting == Slic3r::MixedBlend::Lighting::ThroughLayers)
                        nb.name += " lit|";
                    ConfigOptionStrings *o = pb->project_config
                        .option<ConfigOptionStrings>("mixed_filament_defs", true);
                    o->values.push_back(Slic3r::mixed_blend_to_string(nb));
                    this->init_extruders_data();
                    // select it -- you pressed Mix to paint with it
                    m_selected_extruder_idx = int(m_extruders_colors.size()) - 1;
                    m_mix_a = m_mix_b = 0;
                    m_mix_wa = m_mix_wb = 1;
                    m_mix_lighting = Slic3r::MixedBlend::Lighting::Reflected;
                }
            }
            if (ImGui::IsItemHovered()) {
                std::string tip = _u8L("Alternate layers between these two. Walls blend; "
                                       "a flat top shows one of the two, not the mix.");
                if (semm)
                    tip = _u8L("On this printer every colour shares one nozzle, so a blend "
                               "means a filament change and a purge on EVERY layer. Cheap on "
                               "a machine with a nozzle per colour; very expensive here.");
                if (!picked)     tip = _u8L("Fill both boxes first.");
                else if (same)   tip = _u8L("Pick two different filaments.");
                else if (dupe)   tip = _u8L("That pair AT THAT RATIO already exists. Change a "
                                           "weight to make a different tone of it.");
                else if (!room)  tip = _u8L("No painted slots left: 16 including the real filaments.");
                m_imgui->tooltip(from_u8(tip), max_tooltip_width);
            }

            // How it will be LOOKED AT. Only the prediction changes -- the
            // layers alternate identically whichever is chosen -- so this is
            // safe to change at any time and can never affect a slice.
            // Reflected and "across" share arithmetic today; they are separate
            // because they are different physics and will diverge once
            // per-filament transmission is measurable.
            {
                int lit = (int)m_mix_lighting;
                ImGui::AlignTextToFramePadding();
                m_imgui->text(_L("Seen as"));
                ImGui::SameLine(); ImGui::RadioButton(_L("Reflected").c_str(), &lit, 0);
                ImGui::SameLine(); ImGui::RadioButton(_L("Lit across layers").c_str(), &lit, 1);
                ImGui::SameLine(); ImGui::RadioButton(_L("Lit through layers").c_str(), &lit, 2);
                m_mix_lighting = (Slic3r::MixedBlend::Lighting)lit;
            }
            if (ImGui::IsItemHovered())
                m_imgui->tooltip(_L("For a lamp, shade or anything with an LED inside. "
                                    "Light passes THROUGH the layers instead of reflecting "
                                    "off them, so the darker filament dominates and the "
                                    "swatch is predicted differently. Changes the preview "
                                    "only, never the G-code. Needs thin or translucent "
                                    "walls to show -- a solid black filament passes no "
                                    "light at all."), max_tooltip_width);

            // ---- MATCH A COLOUR ----------------------------------------
            // The other way round: say what you want and be told how to get
            // it. With four filaments there are not four colours available --
            // there are four solids plus every pair at every distinct ratio,
            // which is 4 + 6*19 = 118 candidates. Searching all of them is
            // trivial and finds things no one would think to try, like a
            // usable brown out of red and black.
            ImGui::Separator();
            ImGui::AlignTextToFramePadding();
            m_imgui->text(_L("Match a colour"));
            ImGui::SameLine();
            ImGui::PushItemWidth(120.f * scale);
            ImGui::ColorEdit3("###mix_target", m_mix_target,
                              ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_PickerHueBar);
            ImGui::PopItemWidth();
            ImGui::SameLine();
            if (m_imgui->button(_L("Find closest"))) {
                const ColorRGBA want(m_mix_target[0], m_mix_target[1], m_mix_target[2], 1.f);
                float best = 1e9f;
                int ba = 0, bb = 0, bwa = 1, bwb = 1;
                for (size_t i = 1; i <= n_real; ++i)
                    for (size_t j = i + 1; j <= n_real; ++j)
                        for (int wa = 1; wa <= 5; ++wa)
                            for (int wb = 1; wb <= 5; ++wb) {
                                Slic3r::MixedBlend t;
                                t.components.push_back(Slic3r::MixedComponent{(unsigned int)i, wa});
                                t.components.push_back(Slic3r::MixedComponent{(unsigned int)j, wb});
                                t.lighting = m_mix_lighting;
                                const float d = oklab_distance(want, blend_preview_color(t, physical));
                                if (d < best) { best = d; ba = int(i); bb = int(j); bwa = wa; bwb = wb; }
                            }
                // A solid can beat every blend, and saying so is more useful
                // than inventing a mix that is worse than a filament already
                // loaded. Reported by leaving the slots empty.
                int bsolid = 0;
                for (size_t i = 1; i <= n_real; ++i) {
                    const float d = oklab_distance(want, physical[i-1]);
                    if (d < best) { best = d; bsolid = int(i); }
                }
                if (bsolid) { m_mix_a = m_mix_b = 0; m_mix_match_note = bsolid; }
                else        { m_mix_a = ba; m_mix_b = bb; m_mix_wa = bwa; m_mix_wb = bwb; m_mix_match_note = 0; }
                m_mix_match_dist = best;
            }
            if (ImGui::IsItemHovered())
                m_imgui->tooltip(_L("Searches every pair of loaded filaments at every ratio "
                                    "and fills in whichever comes closest, judged in OKLab so "
                                    "'closest' means closest to the eye. Predicted, not measured."),
                                 max_tooltip_width);
            if (m_mix_match_dist >= 0.f) {
                ImGui::SameLine();
                if (m_mix_match_note > 0)
                    m_imgui->text(from_u8(_u8L("Filament ") + std::to_string(m_mix_match_note)
                                  + _u8L(" on its own is closer than any mix")));
                else {
                    // A raw OKLab distance means nothing to anyone, and the
                    // number alone cannot say "this did not work". The bands
                    // are the usual perceptual ones: under 2 nobody can tell
                    // them apart, past 10 they are plainly different colours.
                    // Saying so is the whole value -- asking for a magenta you
                    // have no filament for should tell you that, not hand you
                    // a ratio and let you print it.
                    const int d = (int)std::lround(m_mix_match_dist * 100.f);
                    const char *verdict = d <= 2  ? "spot on"
                                        : d <= 5  ? "very close"
                                        : d <= 10 ? "close"
                                        : d <= 20 ? "noticeably different"
                                                  : "nothing like it -- you have no filament near this";
                    m_imgui->text(from_u8(_u8L("closest mix: ") + verdict
                                  + " (" + std::to_string(d) + ")"));
                }
            }

            // ---- FINER LAYERS WHERE IT IS BLENDED ----------------------
            // A blend's bands are as wide as the layer height, so halving the
            // layer height halves them. Doing that to the whole model doubles
            // the print; doing it only where a blend actually is costs only
            // that band.
            //
            // No new slicing machinery: a per-Z layer height is already a
            // supported feature (the height range modifier), and the slicer
            // builds its Z list from layer_config_ranges. So this works out
            // which Z ranges carry blend paint and writes ranges for them.
            // A CHECKBOX, NOT A BUTTON. A button leaves no way to tell
            // whether it was ever pressed: the ranges live on the model, the
            // gizmo forgets, and reopening it shows the same button whether
            // the object is already halved or not. So the control reads its
            // state back OFF THE MODEL every frame -- ticked means this object
            // carries half-height ranges right now -- and unticking takes them
            // away again. What you see is the real state, not what the gizmo
            // remembers doing.
            const ModelObject *mo = m_c->selection_info() ? m_c->selection_info()->model_object() : nullptr;
            ModelObject *mo_edit = const_cast<ModelObject *>(mo);
            double lh_cur = 0.2;
            if (PresetBundle *pb = wxGetApp().preset_bundle)
                if (auto *o = pb->prints.get_edited_preset().config.option<ConfigOptionFloat>("layer_height"))
                    lh_cur = o->value;

            bool finer_on = false;
            if (mo != nullptr)
                for (const auto &r : mo->layer_config_ranges)
                    if (r.second.has("layer_height") &&
                        std::abs(r.second.opt_float("layer_height") - lh_cur / 2.0) < 1e-6) {
                        finer_on = true;
                        break;
                    }

            if (!have.empty() && m_imgui->bbl_checkbox(_L("Finer layers on blends"), finer_on)) {
                if (!finer_on) {
                    // Unticked: take back only the ranges that are at half the
                    // current layer height. A range the user made by hand at
                    // some other height is left alone.
                    if (mo_edit != nullptr) {
                        for (auto it = mo_edit->layer_config_ranges.begin();
                             it != mo_edit->layer_config_ranges.end(); ) {
                            if (it->second.has("layer_height") &&
                                std::abs(it->second.opt_float("layer_height") - lh_cur / 2.0) < 1e-6)
                                it = mo_edit->layer_config_ranges.erase(it);
                            else
                                ++it;
                        }
                    }
                    m_finer_note = 0;
                    m_finer_mm   = 0.0;
                } else {
                const size_t n_phys = m_extruders_colors.size() - m_blend_count;
                double lh = 0.2;
                if (PresetBundle *pb = wxGetApp().preset_bundle)
                    if (auto *o = pb->prints.get_edited_preset().config.option<ConfigOptionFloat>("layer_height"))
                        lh = o->value;

                // Z spans of every triangle painted with a blend state. Done
                // per volume and pushed through that volume's transform,
                // because a selector's coordinates are the volume's own.
                // THE SELECTORS ARE NOT INDEXED LIKE volumes. init_model_object()
                // builds one selector per MODEL PART, skipping modifiers and
                // support blockers, so mo->volumes[i] is the wrong volume --
                // and therefore the wrong transform -- the moment an object
                // carries one. Rebuild the same filtered list to index against.
                std::vector<const ModelVolume *> parts;
                if (mo != nullptr)
                    for (const ModelVolume *mv : mo->volumes)
                        if (mv->is_model_part())
                            parts.push_back(mv);

                std::vector<std::pair<double,double>> spans;
                for (size_t i = 0; i < m_triangle_selectors.size(); ++i) {
                    if (!m_triangle_selectors[i] || i >= parts.size()) continue;
                    const Transform3d trafo = parts[i]->get_matrix();
                    for (size_t st = n_phys; st < m_extruders_colors.size(); ++st) {
                        const indexed_triangle_set its =
                            m_triangle_selectors[i]->get_facets((EnforcerBlockerType)(st + 1));
                        if (its.indices.empty()) continue;
                        double lo = 1e9, hi = -1e9;
                        for (const Vec3f &v : its.vertices) {
                            const double z = (trafo * v.cast<double>()).z();
                            lo = std::min(lo, z); hi = std::max(hi, z);
                        }
                        if (hi > lo) spans.emplace_back(lo, hi);
                    }
                }
                // Merge only TRUE overlaps. Merging anything within a layer
                // height of each other would swallow the gap between two
                // separate blended bands and halve the solid colour between
                // them for nothing.
                std::sort(spans.begin(), spans.end());
                std::vector<std::pair<double,double>> merged;
                for (const auto &sp : spans) {
                    if (!merged.empty() && sp.first <= merged.back().second)
                        merged.back().second = std::max(merged.back().second, sp.second);
                    else
                        merged.push_back(sp);
                }
                // WHERE ZERO IS. layer_config_ranges is keyed from the
                // object's FIRST LAYER -- the object list's first range starts
                // at 0.0 and slicing measures it from the object bottom. The
                // spans above are OBJECT space, and ensure_on_bed() levels an
                // object by moving its INSTANCE, never its geometry, so object
                // space keeps whatever min z the mesh was exported with.
                // Without this the halved band lands that far from the paint,
                // silently, and on a mesh exported bottom-at-zero it would
                // have looked correct in testing.
                const double base = mo ? mo->raw_mesh_bounding_box().min.z() : 0.0;

                int added = 0; double total = 0.0;
                if (mo_edit) for (const auto &sp : merged) {
                    // NEAREST layer boundary, not outward. Rounding outward
                    // put the 0.2 -> 0.1 transition a layer or two clear of
                    // the paint, out in the solid colour -- which is the worst
                    // place for it. A layer height change is a step in
                    // volumetric flow, and a flow step mid-run on one head
                    // shows at the seam. On a COLOUR boundary the head changes
                    // anyway, and the prime that comes with the change
                    // re-establishes flow, so the step costs nothing.
                    //
                    // So the range ends where the paint ends, to within half a
                    // layer. The price is that the blend's last band can be
                    // clipped short; a visible line in solid colour is worse.
                    const double z0 = std::max(0.0, std::round((sp.first  - base) / lh) * lh);
                    const double z1 =               std::round((sp.second - base) / lh) * lh;
                    if (z1 - z0 < lh) continue;
                    ModelConfig &cfg = mo_edit->layer_config_ranges[{z0, z1}];
                    cfg.set_key_value("layer_height", new ConfigOptionFloat(lh / 2.0));
                    // "extruder" = 0 means DO NOT CHANGE FILAMENT, and the
                    // object list refuses to show a range without the key at
                    // all -- ObjectList::add_layer_item() returns early on
                    // !config.has("extruder"). Without this the ranges are
                    // invisible in the tree and cannot be deleted, so the
                    // only way out of a mistake would be undo. Same two keys
                    // the object list's own get_default_layer_config() writes.
                    cfg.set_key_value("extruder", new ConfigOptionInt(0));
                    ++added; total += z1 - z0;
                }
                m_finer_note = added;
                m_finer_mm   = total;
                // A silent no-op is the worst outcome: the tick springs back
                // and nothing says why. Name the actual reason.
                if (added == 0)
                    m_finer_why = merged.empty()
                        ? _u8L("nothing on this object is painted with a blend yet")
                        : _u8L("the blended band is under one layer tall");
                else
                    m_finer_why.clear();
                }
            }
            if (ImGui::IsItemHovered())
                m_imgui->tooltip(_L("Halves the layer height over the Z range that actually carries "
                                    "a blend, and nowhere else. Narrower bands read as a colour "
                                    "sooner, and the extra time is paid only over that band. "
                                    "Ticked means this object is halved right now. It is read back "
                                    "from the object, not remembered, so it stays right after a "
                                    "reload. Unticking removes the ranges again. They also appear "
                                    "in the object list, where they can be edited or deleted one "
                                    "at a time. "
                                    "A whole layer has one height, so the Z band is halved across "
                                    "the whole of this object, not only the painted part of it."),
                                 max_tooltip_width);
            if (!m_finer_why.empty()) {
                ImGui::SameLine();
                m_imgui->warning_text(from_u8(m_finer_why));
            }
            if (m_finer_note > 0) {
                ImGui::SameLine();
                m_imgui->text(from_u8(std::to_string(m_finer_note) + _u8L(" range(s), ")
                              + std::to_string((int)std::lround(m_finer_mm)) + _u8L(" mm halved")));
            }

            // take the most recent one back off, for when one gets made by mistake
            if (!have.empty()) {
                ImGui::SameLine();
                if (m_imgui->button(_L("Undo last mix"))) {
                    PresetBundle *pb = wxGetApp().preset_bundle;
                    if (pb != nullptr) {
                        ConfigOptionStrings *o = pb->project_config
                            .option<ConfigOptionStrings>("mixed_filament_defs", true);
                        if (!o->values.empty()) {
                            o->values.pop_back();
                            this->init_extruders_data();
                            m_selected_extruder_idx = 0;
                        }
                    }
                }
                if (ImGui::IsItemHovered())
                    m_imgui->tooltip(_L("Removes the last blend made. Only the last one, "
                                        "because taking one from the middle would renumber "
                                        "the rest and change what is already painted."),
                                     max_tooltip_width);
            }
        }
    }

    // ORCA: Remap filaments section (Border only, Title in border). 
    // Styled as a panel for visual grouping.
    if (ImGui::TreeNodeEx(m_desc.at("perform_remap").c_str(), ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding)){
        render_filament_remap_ui(window_width, max_tooltip_width, scale);

        bool has_mapping = false;
        for (size_t i = 0; i < m_extruder_remap.size(); ++i){
            if(m_extruder_remap[i] != i){
                has_mapping = true;
                break;
            }
        }

        ImGui::Dummy(ImVec2(0,0));

        // ORCA: Add Remap and Cancel buttons (outside the panel)
        m_imgui->disabled_begin(!has_mapping); // disable when no mapping
        // ---- AUTO-MATCH ------------------------------------------------
        // The answer to "this model has more colours than I have toolheads".
        // Orca currently makes you pick a target for every source by hand, and
        // on a ten-colour model that is ten judgement calls about which of your
        // four filaments is least wrong.
        //
        // It does not have to be four. Four filaments give four solids plus
        // every pair at every distinct ratio, and a blend that lands closer
        // than any solid is worth creating. So this searches both, creates the
        // blends it needs while slots remain, and fills the whole table.
        //
        // Judged in OKLab. Nearest in RGB is not nearest to the eye.
        if (m_imgui->button(_L("Auto-match"))) {
            const size_t n_real = m_extruders_colors.size() - m_blend_count;
            const std::vector<ColorRGBA> physical(m_extruders_colors.begin(),
                                                  m_extruders_colors.begin() + n_real);
            PresetBundle *pb = wxGetApp().preset_bundle;
            ConfigOptionStrings *opt = pb ? pb->project_config
                .option<ConfigOptionStrings>("mixed_filament_defs", true) : nullptr;

            for (size_t src : m_used_filaments) {
                if (src >= m_extruders_colors.size()) continue;
                // A source that IS one of the real filaments is already
                // printable; leave it alone rather than remapping it to a
                // blend that merely looks similar.
                if (src < n_real) { m_extruder_remap[src] = src; continue; }

                const ColorRGBA want = m_extruders_colors[src];

                // best existing target, solids and blends already made
                float best = 1e9f; size_t best_i = src;
                for (size_t t = 0; t < m_extruders_colors.size(); ++t) {
                    if (t == src) continue;
                    const float d = oklab_distance(want, m_extruders_colors[t]);
                    if (d < best) { best = d; best_i = t; }
                }

                // can a NEW blend beat it? Only worth the slot if it is
                // meaningfully better -- 0.02 in OKLab is about the point two
                // colours stop looking the same.
                float bd = 1e9f; int ba = 0, bb = 0, bwa = 1, bwb = 1;
                const bool room = m_extruders_colors.size() < GLGizmoMmuSegmentation::EXTRUDERS_LIMIT;
                if (room && opt) {
                    for (size_t i = 1; i <= n_real; ++i)
                        for (size_t j = i + 1; j <= n_real; ++j)
                            for (int wa = 1; wa <= 5; ++wa)
                                for (int wb = 1; wb <= 5; ++wb) {
                                    Slic3r::MixedBlend t;
                                    t.components.push_back(Slic3r::MixedComponent{(unsigned int)i, wa});
                                    t.components.push_back(Slic3r::MixedComponent{(unsigned int)j, wb});
                                    const float d = oklab_distance(want, blend_preview_color(t, physical));
                                    if (d < bd) { bd = d; ba = int(i); bb = int(j); bwa = wa; bwb = wb; }
                                }
                }
                if (ba && bd < best - 0.02f) {
                    Slic3r::MixedBlend nb;
                    nb.components.push_back(Slic3r::MixedComponent{(unsigned int)ba, bwa});
                    nb.components.push_back(Slic3r::MixedComponent{(unsigned int)bb, bwb});
                    nb.name = std::to_string(ba) + "/" + std::to_string(bb)
                            + " " + std::to_string(bwa) + ":" + std::to_string(bwb);
                    opt->values.push_back(Slic3r::mixed_blend_to_string(nb));
                    this->init_extruders_data();
                    m_extruder_remap.resize(m_extruders_colors.size());
                    for (size_t k = 0; k < m_extruder_remap.size(); ++k)
                        if (m_extruder_remap[k] == 0 && k != 0) m_extruder_remap[k] = k;
                    best_i = m_extruders_colors.size() - 1;
                }
                m_extruder_remap[src] = best_i;
            }
        }
        if (ImGui::IsItemHovered())
            m_imgui->tooltip(_L("Fills the table below by colour. Searches your loaded filaments "
                                "and every blend they can make, creates the blends that land "
                                "closer than any solid, and maps each extra colour to the "
                                "nearest. Predicted colours, not measured -- check it before "
                                "you print."), max_tooltip_width);
        ImGui::SameLine();

        if (m_imgui->button(m_desc.at("remap"))) {
            this->remap_filament_assignments();
            // Reset mapping to identity after apply
            for (size_t i = 0; i < m_extruder_remap.size(); ++i) m_extruder_remap[i] = i;
        }
        m_imgui->disabled_end(/*m_is_unknown_font*/);

        if (has_mapping){  // show only when it has mapping
            ImGui::SameLine();
            if (m_imgui->button(m_desc.at("remap_reset"))) {
                // Reset mapping to identity
                for (size_t i = 0; i < m_extruder_remap.size(); ++i) m_extruder_remap[i] = i;
            }
        }

        //ImGui::Dummy(ImVec2(0.0f, 3.f * scale));
        ImGui::TreePop();
    }
    ImGui::PopStyleVar(2); // IndentSpacing ItemSpacing

    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));

    m_imgui->text(m_desc.at("tool_type"));

    std::array<wchar_t, 6> tool_ids;
    tool_ids = { ImGui::CircleButtonIcon, ImGui::SphereButtonIcon, ImGui::TriangleButtonIcon, ImGui::HeightRangeIcon, ImGui::FillButtonIcon, ImGui::GapFillIcon };
    std::array<wchar_t, 6> icons;
    if (m_is_dark_mode)
        icons = { ImGui::CircleButtonDarkIcon, ImGui::SphereButtonDarkIcon, ImGui::TriangleButtonDarkIcon, ImGui::HeightRangeDarkIcon, ImGui::FillButtonDarkIcon, ImGui::GapFillDarkIcon };
    else
        icons = { ImGui::CircleButtonIcon, ImGui::SphereButtonIcon, ImGui::TriangleButtonIcon, ImGui::HeightRangeIcon, ImGui::FillButtonIcon, ImGui::GapFillIcon };
    std::array<wxString, 6> tool_tips = { _L("Circle"), _L("Sphere"), _L("Triangle"), _L("Height Range"), _L("Fill"), _L("Gap Fill") };
    for (int i = 0; i < tool_ids.size(); i++) {
        //std::string  str_label = std::string("");
        //std::wstring btn_name  = icons[i] + boost::nowide::widen(str_label);

        if (i != 0) ImGui::SameLine((empty_button_width + m_imgui->scaled(1.75f)) * i + m_imgui->scaled(1.5f));

        bool is_active = m_current_tool == tool_ids[i];
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding  , 3.f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding   , ImVec2(4.f * scale, 4.f * scale));
        ImGui::PushStyleColor(ImGuiCol_Text         , ImVec4(1,1,1,1)); // ORCA Fixes icon rendered without colors while using Light theme
        ImGui::PushStyleColor(ImGuiCol_Button       , is_active ? ImVec4(0.f, .59f, .53f, .25f) : ImVec4(0,0,0,0));         // ORCA
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, is_active ? ImVec4(0.f, .59f, .53f, .25f) : ImVec4(.6f,.6f,.6f,.2f)); // ORCA
        ImGui::PushStyleColor(ImGuiCol_ButtonActive , is_active ? ImVec4(0.f, .59f, .53f, .30f) : ImVec4(0,0,0,0));         // ORCA
        ImGui::PushStyleColor(ImGuiCol_Border       , is_active ? ImGuiWrapper::COL_ORCA        : ImVec4(0,0,0,0));         // ORCA
        ImGui::PushStyleColor(ImGuiCol_BorderActive , is_active ? ImGuiWrapper::COL_ORCA        : ImVec4(0,0,0,0));         // ORCA matched color for fixing flicker on click
        bool btn_clicked = m_imgui->glyph_button(icons[i], ImVec2(16.f  * scale, 16.f  * scale)); // ORCA glyph_button for fixing unequal paddings
        ImGui::PopStyleColor(6);
        ImGui::PopStyleVar(3);

        if (btn_clicked && m_current_tool != tool_ids[i]) {
            m_current_tool = tool_ids[i];
            for (auto &triangle_selector : m_triangle_selectors) {
                triangle_selector->seed_fill_unselect_all_triangles();
                triangle_selector->request_update_render_data();
            }
        }

        if (ImGui::IsItemHovered()) {
            m_imgui->tooltip(tool_tips[i], max_tooltip_width);
        }
    }

    ImGui::Dummy(ImVec2(0.0f, ImGui::GetFontSize() * 0.1));

    if (m_current_tool != old_tool)
        this->tool_changed(old_tool, m_current_tool);

    if (m_current_tool == ImGui::CircleButtonIcon || m_current_tool == ImGui::SphereButtonIcon) {
        if (m_current_tool == ImGui::CircleButtonIcon)
            m_cursor_type = TriangleSelector::CursorType::CIRCLE;
        else
             m_cursor_type = TriangleSelector::CursorType::SPHERE;
        m_tool_type = ToolType::BRUSH;

        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc.at("cursor_size"));
        ImGui::SameLine(sliders_left_width);
        ImGui::PushItemWidth(sliders_width);
        m_imgui->bbl_slider_float_style("##cursor_radius", &m_cursor_radius, CursorRadiusMin, CursorRadiusMax, "%.2f", 1.0f, true);
        ImGui::SameLine(drag_left_width + sliders_left_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        ImGui::BBLDragFloat("##cursor_radius_input", &m_cursor_radius, 0.05f, 0.0f, 0.0f, "%.2f");

        if (m_imgui->bbl_checkbox(_L("Vertical"), m_vertical_only)) {
            if (m_vertical_only) {
                m_horizontal_only = false;
            }
        }
        if (m_imgui->bbl_checkbox(_L("Horizontal"), m_horizontal_only)) {
            if (m_horizontal_only) {
                m_vertical_only = false;
            }
        }
    } 
    else if (m_current_tool == ImGui::TriangleButtonIcon) {
        m_cursor_type = TriangleSelector::CursorType::POINTER;
        m_tool_type   = ToolType::BRUSH;

        if (m_imgui->bbl_checkbox(_L("Vertical"), m_vertical_only)) {
            if (m_vertical_only) {
                m_horizontal_only = false;
            }
        }
        if (m_imgui->bbl_checkbox(_L("Horizontal"), m_horizontal_only)) {
            if (m_horizontal_only) {
                m_vertical_only = false;
            }
        }
    } 
    else if (m_current_tool == ImGui::FillButtonIcon) {
        m_cursor_type = TriangleSelector::CursorType::POINTER;
        m_tool_type = ToolType::BUCKET_FILL;

        if (m_detect_geometry_edge) {
            ImGui::AlignTextToFramePadding();
            m_imgui->text(m_desc["smart_fill_angle"]);
            std::string format_str = std::string("%.f") + I18N::translate_utf8("°", "Face angle threshold,"
                                                                                    "placed after the number with no whitespace in between.");
            ImGui::SameLine(sliders_left_width);
            ImGui::PushItemWidth(sliders_width);
            if (m_imgui->bbl_slider_float_style("##smart_fill_angle", &m_smart_fill_angle, SmartFillAngleMin, SmartFillAngleMax, format_str.data(), 1.0f, true))
                for (auto &triangle_selector : m_triangle_selectors) {
                    triangle_selector->seed_fill_unselect_all_triangles();
                    triangle_selector->request_update_render_data();
                }
            ImGui::SameLine(drag_left_width + sliders_left_width);
            ImGui::PushItemWidth(1.5 * slider_icon_width);
            ImGui::BBLDragFloat("##smart_fill_angle_input", &m_smart_fill_angle, 0.05f, 0.0f, 0.0f, "%.2f");
        } else {
            // set to negative value to disable edge detection
            m_smart_fill_angle = -1.f;
        }
                
        m_imgui->bbl_checkbox(m_desc["edge_detection"], m_detect_geometry_edge);
    } 
    else if (m_current_tool == ImGui::HeightRangeIcon) {
        m_tool_type   = ToolType::BRUSH;
        m_cursor_type = TriangleSelector::CursorType::HEIGHT_RANGE;
        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc["height_range"] + ":");
        ImGui::SameLine(sliders_left_width);
        ImGui::PushItemWidth(sliders_width);
        std::string format_str = std::string("%.2f") + I18N::translate_utf8("mm", "Height range," "Facet in [cursor z, cursor z + height] will be selected.");
        m_imgui->bbl_slider_float_style("##cursor_height", &m_cursor_height, CursorHeightMin, CursorHeightMax, format_str.data(), 1.0f, true);
        ImGui::SameLine(drag_left_width + sliders_left_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        ImGui::BBLDragFloat("##cursor_height_input", &m_cursor_height, 0.05f, 0.0f, 0.0f, "%.2f");
    }
    else if (m_current_tool == ImGui::GapFillIcon) {
        m_tool_type = ToolType::GAP_FILL;
        m_cursor_type = TriangleSelector::CursorType::POINTER;
        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc["gap_area"] + ":");
        ImGui::SameLine(sliders_left_width);
        ImGui::PushItemWidth(sliders_width);
        std::string format_str = std::string("%.2f") + I18N::translate_utf8("", "Triangle patch area threshold,""triangle patch will be merged to neighbor if its area is less than threshold");
        m_imgui->bbl_slider_float_style("##gap_area", &TriangleSelectorPatch::gap_area, TriangleSelectorPatch::GapAreaMin, TriangleSelectorPatch::GapAreaMax, format_str.data(), 1.0f, true);
        ImGui::SameLine(drag_left_width + sliders_left_width);
        ImGui::PushItemWidth(1.5 * slider_icon_width);
        ImGui::BBLDragFloat("##gap_area_input", &TriangleSelectorPatch::gap_area, 0.05f, 0.0f, 0.0f, "%.2f");

        // Apply Gap fill button
        if (m_imgui->button(m_desc.at("perform"))) {
            Plater::TakeSnapshot snapshot(wxGetApp().plater(), "Gap fill", UndoRedo::SnapshotType::GizmoAction);

            for (int i = 0; i < m_triangle_selectors.size(); i++) {
                TriangleSelectorPatch* ts_mm = dynamic_cast<TriangleSelectorPatch*>(m_triangle_selectors[i].get());
                ts_mm->update_selector_triangles();
                ts_mm->request_update_render_data(true);
            }
            update_model_object();
            m_parent.set_as_dirty();
        }
    }

    ImGui::Separator();
    if (m_c->object_clipper()->get_position() == 0.f) {
        ImGui::AlignTextToFramePadding();
        m_imgui->text(m_desc.at("clipping_of_view"));
    } else {
        if (m_imgui->button(m_desc.at("reset_direction"))) {
            wxGetApp().CallAfter([this]() { m_c->object_clipper()->set_position_by_ratio(-1., false); });
        }
    }

    auto clp_dist = float(m_c->object_clipper()->get_position());
    ImGui::SameLine(sliders_left_width);
    ImGui::PushItemWidth(sliders_width);
    bool slider_clp_dist = m_imgui->bbl_slider_float_style("##clp_dist", &clp_dist, 0.f, 1.f, "%.2f", 1.0f, true);
    ImGui::SameLine(drag_left_width + sliders_left_width);
    ImGui::PushItemWidth(1.5 * slider_icon_width);
    bool b_clp_dist_input = ImGui::BBLDragFloat("##clp_dist_input", &clp_dist, 0.05f, 0.0f, 0.0f, "%.2f");

    if (slider_clp_dist || b_clp_dist_input) {
        m_c->object_clipper()->set_position_by_ratio(clp_dist, true);
    }

    ImGui::Separator();

    render_tooltip_button(x, y);

    ImGui::SameLine();
    m_imgui->disabled_begin(m_c->selection_info()->model_object()->is_mm_painted() == false);
    if (m_imgui->button(m_desc.at("remove_all"))) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), "Reset selection", UndoRedo::SnapshotType::GizmoAction);
        ModelObject *        mo  = m_c->selection_info()->model_object();
        int                  idx = -1;
        for (ModelVolume *mv : mo->volumes)
            if (mv->is_model_part()) {
                ++idx;
                m_triangle_selectors[idx]->reset();
                m_triangle_selectors[idx]->request_update_render_data(true);
            }

        update_model_object();
        m_parent.set_as_dirty();
    }
    m_imgui->disabled_end();

    ImGui::SameLine();
    GLGizmoUtils::begin_right_aligned_buttons({_L("Done")});
    if (m_imgui->button(_L("Done"))) {
        m_parent.reset_all_gizmos();
    }

    ImGui::PopStyleVar(1); // ImGuiStyleVar_FramePadding
    GizmoImguiEnd();

    // BBS
    ImGuiWrapper::pop_toolbar_style();
}


void GLGizmoMmuSegmentation::update_model_object()
{
    bool updated = false;
    ModelObject* mo = m_c->selection_info()->model_object();
    int idx = -1;
    for (ModelVolume* mv : mo->volumes) {
        if (! mv->is_model_part())
            continue;
        ++idx;
        updated |= mv->mmu_segmentation_facets.set(*m_triangle_selectors[idx].get());
    }

    if (updated) {
        const ModelObjectPtrs &mos = wxGetApp().model().objects;
        size_t obj_idx = std::find(mos.begin(), mos.end(), mo) - mos.begin();
        wxGetApp().obj_list()->update_info_items(obj_idx);
        wxGetApp().plater()->get_partplate_list().notify_instance_update(obj_idx, 0);
        m_parent.post_event(SimpleEvent(EVT_GLCANVAS_SCHEDULE_BACKGROUND_PROCESS));

        // ORCA: Refresh cache
        this->update_used_filaments();
    }
}

void GLGizmoMmuSegmentation::init_model_triangle_selectors()
{
    const ModelObject *mo = m_c->selection_info()->model_object();
    m_triangle_selectors.clear();
    m_volumes_extruder_idxs.clear();

    // Don't continue when extruders colors are not initialized
    if(m_extruders_colors.empty())
        return;

    // BBS: Don't continue when model object is null
    if (mo == nullptr)
        return;

    for (const ModelVolume *mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;

        int extruder_idx = (mv->extruder_id() > 0) ? mv->extruder_id() - 1 : 0;
        std::vector<ColorRGBA> ebt_colors;
        ebt_colors.push_back(m_extruders_colors[size_t(extruder_idx)]);
        ebt_colors.insert(ebt_colors.end(), m_extruders_colors.begin(), m_extruders_colors.end());

        // This mesh does not account for the possible Z up SLA offset.
        const TriangleMesh* mesh = &mv->mesh();
        m_triangle_selectors.emplace_back(std::make_unique<TriangleSelectorPatch>(*mesh, ebt_colors, 0.2));
        // Reset of TriangleSelector is done inside TriangleSelectorMmGUI's constructor, so we don't need it to perform it again in deserialize().
        EnforcerBlockerType max_ebt = (EnforcerBlockerType)std::min(m_extruders_colors.size(), (size_t)EnforcerBlockerType::ExtruderMax);
        m_triangle_selectors.back()->deserialize(mv->mmu_segmentation_facets.get_data(), false, max_ebt);
        m_triangle_selectors.back()->request_update_render_data();
        m_triangle_selectors.back()->set_wireframe_needed(true);
        m_volumes_extruder_idxs.push_back(mv->extruder_id());
    }
}

void GLGizmoMmuSegmentation::update_triangle_selectors_colors()
{
    for (int i = 0; i < m_triangle_selectors.size(); i++) {
        TriangleSelectorPatch* selector = dynamic_cast<TriangleSelectorPatch*>(m_triangle_selectors[i].get());
        int extruder_idx = m_volumes_extruder_idxs[i];
        int extruder_color_idx = std::max(0, extruder_idx - 1);
        std::vector<ColorRGBA> ebt_colors;
        ebt_colors.push_back(m_extruders_colors[extruder_color_idx]);
        ebt_colors.insert(ebt_colors.end(), m_extruders_colors.begin(), m_extruders_colors.end());
        selector->set_ebt_colors(ebt_colors);
    }
}

void GLGizmoMmuSegmentation::update_from_model_object(bool first_update)
{
    wxBusyCursor wait;

    // Extruder colors need to be reloaded before calling init_model_triangle_selectors to render painted triangles
    // using colors from loaded 3MF and not from printer profile in Slicer.
    if (int prev_extruders_count = int(m_extruders_colors.size());
        prev_extruders_count != wxGetApp().filaments_cnt() || wxGetApp().plater()->get_extruders_colors() != m_extruders_colors)
        this->init_extruders_data();

    this->init_model_triangle_selectors();

    // ORCA: Refresh cache when model changes
    this->update_used_filaments();
}

void GLGizmoMmuSegmentation::tool_changed(wchar_t old_tool, wchar_t new_tool)
{
    if ((old_tool == ImGui::GapFillIcon && new_tool == ImGui::GapFillIcon) ||
        (old_tool != ImGui::GapFillIcon && new_tool != ImGui::GapFillIcon))
        return;

    for (auto& selector_ptr : m_triangle_selectors) {
        TriangleSelectorPatch* tsp = dynamic_cast<TriangleSelectorPatch*>(selector_ptr.get());
        tsp->set_filter_state(new_tool == ImGui::GapFillIcon);
    }
}

PainterGizmoType GLGizmoMmuSegmentation::get_painter_type() const
{
    return PainterGizmoType::MM_SEGMENTATION;
}

// BBS
ColorRGBA GLGizmoMmuSegmentation::get_cursor_hover_color() const
{
    if (m_selected_extruder_idx < m_extruders_colors.size())
        return m_extruders_colors[m_selected_extruder_idx];
    else
        return m_extruders_colors[0];
}

void GLGizmoMmuSegmentation::on_set_state()
{
    GLGizmoPainterBase::on_set_state();

    if (get_state() == Off) {
        ModelObject* mo = m_c->selection_info()->model_object();
        if (mo) Slic3r::save_object_mesh(*mo);
        m_parent.post_event(SimpleEvent(EVT_GLCANVAS_FORCE_UPDATE));
        if (m_current_tool == ImGui::GapFillIcon) {//exit gap fill
            m_current_tool = ImGui::CircleButtonIcon;
        }
    }
}

wxString GLGizmoMmuSegmentation::handle_snapshot_action_name(bool shift_down, GLGizmoPainterBase::Button button_down) const
{
    wxString action_name;
    if (shift_down)
        action_name = _L("Remove painted color");
    else {
        action_name        = GUI::format(_L("Painted using: Filament %1%"), m_selected_extruder_idx);
    }
    return action_name;
}

void GLMmSegmentationGizmo3DScene::release_geometry() {
    if (this->vertices_VBO_id) {
        glsafe(::glDeleteBuffers(1, &this->vertices_VBO_id));
        this->vertices_VBO_id = 0;
    }
    for(auto &triangle_indices_VBO_id : triangle_indices_VBO_ids) {
        glsafe(::glDeleteBuffers(1, &triangle_indices_VBO_id));
        triangle_indices_VBO_id = 0;
    }
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        if (this->vertices_VAO_id > 0) {
            glsafe(::glDeleteVertexArrays(1, &this->vertices_VAO_id));
            this->vertices_VAO_id = 0;
        }
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES

    this->clear();
}

void GLMmSegmentationGizmo3DScene::render(size_t triangle_indices_idx) const
{
    assert(triangle_indices_idx < this->triangle_indices_VBO_ids.size());
    assert(this->triangle_patches.size() == this->triangle_indices_VBO_ids.size());
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        assert(this->vertices_VAO_id != 0);
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    assert(this->vertices_VBO_id != 0);
    assert(this->triangle_indices_VBO_ids[triangle_indices_idx] != 0);

    GLShaderProgram* shader = wxGetApp().get_current_shader();
    if (shader == nullptr)
        return;

#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        glsafe(::glBindVertexArray(this->vertices_VAO_id));
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    // the following binding is needed to set the vertex attributes
    glsafe(::glBindBuffer(GL_ARRAY_BUFFER, this->vertices_VBO_id));
    const GLint position_id = shader->get_attrib_location("v_position");
    if (position_id != -1) {
        glsafe(::glVertexAttribPointer(position_id, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (GLvoid*)0));
        glsafe(::glEnableVertexAttribArray(position_id));
    }

    // Render using the Vertex Buffer Objects.
    if (this->triangle_indices_VBO_ids[triangle_indices_idx] != 0 &&
        this->triangle_indices_sizes[triangle_indices_idx] > 0) {
        glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->triangle_indices_VBO_ids[triangle_indices_idx]));
        glsafe(::glDrawElements(GL_TRIANGLES, GLsizei(this->triangle_indices_sizes[triangle_indices_idx]), GL_UNSIGNED_INT, nullptr));
        glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
    }

    if (position_id != -1)
        glsafe(::glDisableVertexAttribArray(position_id));

    glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        glsafe(::glBindVertexArray(0));
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
}

void GLMmSegmentationGizmo3DScene::finalize_vertices()
{
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        assert(this->vertices_VAO_id == 0);
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    assert(this->vertices_VBO_id == 0);
    if (!this->vertices.empty()) {
#if !SLIC3R_OPENGL_ES
        if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
            glsafe(::glGenVertexArrays(1, &this->vertices_VAO_id));
            glsafe(::glBindVertexArray(this->vertices_VAO_id));
#if !SLIC3R_OPENGL_ES
        }
#endif // !SLIC3R_OPENGL_ES

        glsafe(::glGenBuffers(1, &this->vertices_VBO_id));
        glsafe(::glBindBuffer(GL_ARRAY_BUFFER, this->vertices_VBO_id));
        glsafe(::glBufferData(GL_ARRAY_BUFFER, this->vertices.size() * sizeof(float), this->vertices.data(), GL_STATIC_DRAW));
        glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
        this->vertices.clear();

#if !SLIC3R_OPENGL_ES
        if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
            glsafe(::glBindVertexArray(0));
#if !SLIC3R_OPENGL_ES
        }
#endif // !SLIC3R_OPENGL_ES
    }
}

void GLMmSegmentationGizmo3DScene::finalize_triangle_indices()
{
    triangle_indices_VBO_ids.resize(this->triangle_patches.size());
    triangle_indices_sizes.resize(this->triangle_patches.size());
    assert(std::all_of(triangle_indices_VBO_ids.cbegin(), triangle_indices_VBO_ids.cend(), [](const auto &ti_VBO_id) { return ti_VBO_id == 0; }));

    for (size_t buffer_idx = 0; buffer_idx < this->triangle_patches.size(); ++buffer_idx) {
        std::vector<int>& triangle_indices = this->triangle_patches[buffer_idx].triangle_indices;
        triangle_indices_sizes[buffer_idx] = triangle_indices.size();
        if (!triangle_indices.empty()) {
            glsafe(::glGenBuffers(1, &this->triangle_indices_VBO_ids[buffer_idx]));
            glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->triangle_indices_VBO_ids[buffer_idx]));
            glsafe(::glBufferData(GL_ELEMENT_ARRAY_BUFFER, triangle_indices.size() * sizeof(int), triangle_indices.data(), GL_STATIC_DRAW));
            glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
            triangle_indices.clear();
        }
    }
}

// ORCA: Update the cache of used filaments (both base volume extruders and painted triangles)
void GLGizmoMmuSegmentation::update_used_filaments()
{
    m_used_filaments.clear();

    // Add base extruder IDs from volumes (unpainted areas)
    for (int ext_id : m_volumes_extruder_idxs) {
        // ext_id is 1-based (1 = Extruder 1), 0 = Default (usually maps to first available or object default)
        // Here we assume 0 maps to index 0 (Extruder 1) for simplicity in display, 
        // or we should check logic in init_model_triangle_selectors where it does:
        // int extruder_idx = (mv->extruder_id() > 0) ? mv->extruder_id() - 1 : 0;
        int idx = (ext_id > 0) ? ext_id - 1 : 0;
        if (idx >= 0 && idx < m_extruders_colors.size())
             m_used_filaments.insert((size_t)idx);
    }

    // Add painted states
    for (const auto& selector : m_triangle_selectors) {
        if (!selector) continue;
        TriangleSelector::TriangleSplittingData data = selector->serialize();
        std::vector<EnforcerBlockerType> states = TriangleSelector::extract_used_facet_states(data);
        for (EnforcerBlockerType s : states) {
             int idx = (int)s - (int)EnforcerBlockerType::Extruder1;
             if (idx >= 0 && idx < m_extruders_colors.size())
                 m_used_filaments.insert((size_t)idx);
        }
    }
}

void GLGizmoMmuSegmentation::render_filament_remap_ui(float window_width, float max_tooltip_width, float scale)
{
    size_t n_extr = std::min((size_t)EnforcerBlockerType::ExtruderMax, m_extruders_colors.size());

    int displayed_count = 0;
    const int max_per_line = 8;

    // ORCA: Use m_used_filaments to show only relevant source filaments
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(7.f * scale, 7.f * scale));
    for (size_t src : m_used_filaments) {
        if (src >= n_extr) continue;

        if (displayed_count > 0 && (displayed_count % max_per_line != 0))
            ImGui::SameLine();
        
        std::string pop_id = "popup_" + std::to_string(src);

        bool src_clicked = draw_color_button(
            (int)src + 1,                              // idx
            "###remap_src_",                           // button_id
            m_extruders_colors[src],                   // color
            m_extruders_colors[m_extruder_remap[src]], // mapped_color (shows bubble if not matches with Color)
            ImGui::IsPopupOpen(pop_id.c_str()),        // is_active
            scale
        );

        if (src_clicked) {
            // Calculate popup position centered below the current button
            ImVec2 button_pos = ImGui::GetItemRectMin();
            ImVec2 button_size = ImGui::GetItemRectSize();

            // Ensure popup is within the main viewport bounds
            int   dst_count   = (int)std::min(n_extr, (size_t)max_per_line);
            float est_popup_w = button_size.x * dst_count
                              + ImGui::GetStyle().ItemSpacing.x * (dst_count - 1)
                              + ImGui::GetStyle().WindowPadding.x * 2.f;

            ImGuiViewport* vp = ImGui::GetMainViewport();
            float right_limit = vp->WorkPos.x + vp->WorkSize.x - est_popup_w * 0.5f; // pivot is 0.5 so subtract half
            float centered_x  = button_pos.x + button_size.x * 0.5f;                 // pivot 0.5 just needs center x

            ImVec2 popup_pos(std::min(centered_x, right_limit), button_pos.y + button_size.y);

            ImGui::SetNextWindowPos(popup_pos, ImGuiCond_Appearing, ImVec2(0.5f, -0.1f));
            ImGui::SetNextWindowBgAlpha(1.0f); // Ensure full opacity
            ImGui::OpenPopup(pop_id.c_str());
        }

        if (ImGui::IsItemHovered() && src != m_extruder_remap[src]) // show tooltip if it has mapping info
            m_imgui->tooltip(std::to_string(src + 1) + " >> " + std::to_string(m_extruder_remap[src] + 1), max_tooltip_width);
        
        // Apply popup styling before BeginPopup using standard Orca colors
        ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding  , 8.0f * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 2.0f * scale); // thicker & colored border to prevent mixing with main window. Current ImGui version not supports shadows
        ImGui::PushStyleColor(ImGuiCol_PopupBg, ImGui::GetStyleColorVec4(ImGuiCol_WindowBg));
        ImGui::PushStyleColor(ImGuiCol_Border , ImGui::ColorConvertFloat4ToU32(ImGuiWrapper::COL_ORCA));
        
        if (ImGui::BeginPopup(pop_id.c_str())) {
            
            m_imgui->text(_L("To:"));

            for (int dst = 0; dst < (int)n_extr; ++dst) {
                if (dst > 0 && (dst % max_per_line != 0))
                     ImGui::SameLine();
                bool dst_clicked = draw_color_button(
                    dst + 1,                      // idx
                    "###remap_dst_",              // button_id
                    m_extruders_colors[dst],      // color
                    m_extruders_colors[dst],      // mapped_color (non fuctional in here)
                    m_extruder_remap[src] == dst, // is_active
                    scale
                );
                if (dst_clicked) {
                    m_extruder_remap[src] = dst;
                    // update the source button color immediately
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::Dummy(ImVec2(0.0f, 2.f * scale));
            ImGui::EndPopup();
        }
        
        // Clean up popup styling (always pop, whether popup was open or not)
        ImGui::PopStyleColor(2); // PopupBg and Border
        ImGui::PopStyleVar(2);   // PopupRounding and PopupBorderSize
        
        displayed_count++;
    }
    ImGui::PopStyleVar(1); // ItemSpacing
}

void GLGizmoMmuSegmentation::remap_filament_assignments()
{
    if (m_extruder_remap.empty())
        return;

    constexpr size_t MAX_EBT = (size_t)EnforcerBlockerType::ExtruderMax;
    EnforcerBlockerStateMap state_map;

    // identity mapping by default
    for (size_t i = 0; i <= MAX_EBT; ++i)
        state_map[i] = static_cast<EnforcerBlockerType>(i);

    size_t n_extr = std::min(m_extruder_remap.size(), MAX_EBT);
    const int start_extruder = (int) EnforcerBlockerType::Extruder1;
    bool   any_change = false;
    for (size_t src = 0; src < n_extr; ++src) {
        size_t dst = m_extruder_remap[src];
        if (dst != src) {
            state_map[src+start_extruder] = static_cast<EnforcerBlockerType>(dst+start_extruder);
            any_change     = true;
        }
    }
    if (!any_change)
        return;

    Plater::TakeSnapshot snapshot(wxGetApp().plater(),
                                  "Remap filament assignments",
                                  UndoRedo::SnapshotType::GizmoAction);

    bool updated = false;
    int idx = -1;
    ModelObject* mo = m_c->selection_info()->model_object();
    if (!mo) return;

    bool volume_extruder_changed = false;

    for (ModelVolume* mv : mo->volumes) {
        if (!mv->is_model_part()) continue;
        ++idx;
        TriangleSelectorGUI* ts = m_triangle_selectors[idx].get();
        if (!ts) continue;

        // Remap painted triangles
        ts->remap_triangle_state(state_map);
        ts->request_update_render_data(true);

        // ORCA: Remap base volume extruder as well if selected
        int current_ext_id = mv->extruder_id();
        int current_idx = (current_ext_id > 0) ? current_ext_id - 1 : 0;

        if (current_idx >= 0 && current_idx < m_extruder_remap.size()) {
            size_t dest_idx = m_extruder_remap[current_idx];
            if (dest_idx != current_idx) {
                // Check if volume has its own extruder config or uses object's fallback                                                                                                                                            
                const ConfigOption *vol_opt = mv->config.option("extruder");                                                                                                                                                        
                if (vol_opt != nullptr && vol_opt->getInt() != 0) {                                                                                                                                                                 
                    // Volume has its own extruder setting, update it                                                                                                                                                               
                    mv->config.set("extruder", (int)dest_idx + 1);                                                                                                                                                                  
                } else {                                                                                                                                                                                                            
                    // Volume uses object's extruder setting, update the object                                                                                                                                                     
                    mo->config.set("extruder", (int)dest_idx + 1);                                                                                                                                                                  
                }      
                if (idx < m_volumes_extruder_idxs.size())
                    m_volumes_extruder_idxs[idx] = (int)dest_idx + 1;
                volume_extruder_changed = true;
            }
        }

        updated = true;
    }

    if (updated) {
        // ORCA: Update renderer colors if base volume extruder changed
        if (volume_extruder_changed) {
            this->update_triangle_selectors_colors();
            // ORCA: Update GUI_ObjectList extruder column to reflect the new extruder value
            wxGetApp().obj_list()->update_objects_list_filament_column(wxGetApp().filaments_cnt());
        }

        // ORCA: Removed "Filament remapping finished" notification to reduce UI noise.
        update_model_object();
        m_parent.set_as_dirty();
        
        // ORCA: Refresh used filaments cache
        this->update_used_filaments();
    }
}

} // namespace Slic3r
