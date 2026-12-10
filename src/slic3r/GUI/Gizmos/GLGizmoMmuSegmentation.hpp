#ifndef slic3r_GLGizmoMmuSegmentation_hpp_
#define slic3r_GLGizmoMmuSegmentation_hpp_

#include "GLGizmoPainterBase.hpp"
#include "libslic3r/MixedFilament.hpp"
#include "slic3r/GUI/I18N.hpp"

namespace Slic3r::GUI {

class GLMmSegmentationGizmo3DScene
{
public:
    GLMmSegmentationGizmo3DScene() = delete;

    explicit GLMmSegmentationGizmo3DScene(size_t triangle_indices_buffers_count)
    {
    }

    virtual ~GLMmSegmentationGizmo3DScene() { release_geometry(); }

    [[nodiscard]] inline bool has_VBOs(size_t triangle_indices_idx) const
    {
        assert(triangle_indices_idx < this->triangle_patches.size());
        return this->triangle_indices_VBO_ids[triangle_indices_idx] != 0;
    }

    // Release the geometry data, release OpenGL VBOs.
    void release_geometry();
    // Finalize the initialization of the geometry, upload the geometry to OpenGL VBO objects
    // and possibly releasing it if it has been loaded into the VBOs.
    void finalize_vertices();
    // Finalize the initialization of the indices, upload the indices to OpenGL VBO objects
    // and possibly releasing it if it has been loaded into the VBOs.
    void finalize_triangle_indices();

    void clear()
    {
        this->vertices.clear();
        // BBS
        this->triangle_indices_VBO_ids.clear();
        this->triangle_indices_sizes.clear();

        for (TrianglePatch& patch : this->triangle_patches)
            patch.triangle_indices.clear();
        this->triangle_patches.clear();
    }

    void render(size_t triangle_indices_idx) const;

    std::vector<float>            vertices;
    //std::vector<std::vector<int>> triangle_indices;

    // BBS
    std::vector<TrianglePatch>    triangle_patches;

    // When the triangle indices are loaded into the graphics card as Vertex Buffer Objects,
    // the above mentioned std::vectors are cleared and the following variables keep their original length.
    std::vector<size_t> triangle_indices_sizes;

    // IDs of the Vertex Array Objects, into which the geometry has been loaded.
    // Zero if the VBOs are not sent to GPU yet.
    unsigned int              vertices_VAO_id{ 0 };
    unsigned int              vertices_VBO_id{0};
    std::vector<unsigned int> triangle_indices_VBO_ids;
};

class GLGizmoMmuSegmentation : public GLGizmoPainterBase
{
public:
    GLGizmoMmuSegmentation(GLCanvas3D& parent, const std::string& icon_filename, unsigned int sprite_id);
    ~GLGizmoMmuSegmentation() override = default;

    void render_painter_gizmo() override;

    void data_changed(bool is_serializing) override;

    // TriangleSelector::serialization/deserialization has a limit to store 19 different states.
    // EXTRUDER_LIMIT + 1 states are used to storing the painting because also uncolored triangles are stored.
    // When increasing EXTRUDER_LIMIT, it needs to ensure that TriangleSelector::serialization/deserialization
    // will be also extended to support additional states, requiring at least one state to remain free out of 19 states.
    static const constexpr size_t EXTRUDERS_LIMIT = 16;

    const float get_cursor_radius_min() const override { return CursorRadiusMin; }

    // BBS
    bool on_number_key_down(int number);
    bool on_key_down_select_tool_type(int keyCode);

protected:
    // BBS
    ColorRGBA get_cursor_hover_color() const override;
    void on_set_state() override;

    EnforcerBlockerType get_left_button_state_type() const override { return EnforcerBlockerType(m_selected_extruder_idx + 1); }
    EnforcerBlockerType get_right_button_state_type() const override { return EnforcerBlockerType(-1); }

    void on_render_input_window(float x, float y, float bottom_limit) override;
    std::string on_get_name() const override;
    void render_tooltip_button(float x, float y);
    bool on_is_selectable() const override;
    bool on_is_activable() const override;

    wxString handle_snapshot_action_name(bool shift_down, Button button_down) const override;

    std::string get_gizmo_entering_text() const override { return _u8L("Entering color painting"); }
    std::string get_gizmo_leaving_text() const override { return _u8L("Leaving color painting"); }
    std::string get_action_snapshot_name() const override { return _u8L("Color painting editing"); }

    // BBS
    size_t                            m_selected_extruder_idx = 0;
    std::vector<ColorRGBA>            m_extruders_colors;
    std::vector<int>                  m_volumes_extruder_idxs;

    // BBS
    wchar_t                           m_current_tool = 0;
    bool                              m_detect_geometry_edge = true;
    
    // Filament remap feature
    std::vector<size_t>               m_extruder_remap;      // index → target extruder index
    // ORCA: Cache used filaments to filter UI
    std::set<size_t>                  m_used_filaments;      // Set of used filament indices (cached)

    static const constexpr float      CursorRadiusMin = 0.1f; // cannot be zero

// Widened from private so GLGizmoLayerHeight can inherit the whole painting
// machinery -- selectors, cursor, smart fill, undo -- and replace only the
// panel. It paints the same facets with the same states; the difference is
// that its state is a blend of a filament with itself, which changes the
// layer height without changing the colour.
protected:
    bool on_init() override;

    // BBS. remove const.
    void update_model_object() override;
    //BBS: add logic to distinguish the first_time_update and later_update
    void update_from_model_object(bool first_update = false) override;
    void tool_changed(wchar_t old_tool, wchar_t new_tool);

    void on_opening() override;
    void on_shutdown() override;
    PainterGizmoType get_painter_type() const override;

    void init_model_triangle_selectors();

    // ORCA
    // show_index: the swatch paints `idx` on itself as its visible label, which
    // is what the filament swatches want -- idx is the filament number there.
    // A caller passing idx purely as a unique widget id must pass false, or the
    // id is painted on the button.
    bool draw_color_button(int idx, std::string id_str, const ColorRGBA& color, ColorRGBA& map_color, bool active, float scale, bool show_index = true);

    // Blends: colours made by alternating layers between loaded filaments.
    // They live at the end of m_extruders_colors, so m_blend_count says how
    // many of the swatches are blends rather than real tools.
    static std::vector<Slic3r::MixedBlend> project_blends();
    static ColorRGBA blend_preview_color(const Slic3r::MixedBlend &b,
                                         const std::vector<ColorRGBA> &physical);
    size_t m_blend_count { 0 };
    int    m_mix_a { 0 };   // 0 = empty, waiting to be filled
    int    m_mix_b { 0 };
    int    m_mix_c { 0 };   // optional third, 0 = not used
    int    m_mix_wa { 1 };  // layers per cycle each side owns
    int    m_mix_wb { 1 };
    int    m_mix_wc { 1 };
    // Which way light crosses the layers; prediction only, never the G-code.
    Slic3r::MixedBlend::Lighting m_mix_lighting { Slic3r::MixedBlend::Lighting::Reflected };
    float  m_mix_target[3] { 0.6f, 0.6f, 0.6f };  // the colour you are asking for
    float  m_mix_match_dist { -1.f };             // OKLab distance of the last match
    int    m_mix_match_note { 0 };                // >0: a solid filament beat every mix
    int    m_finer_note { 0 };                    // height ranges added last time
    double m_finer_mm   { 0.0 };                  // mm of Z halved
    std::string m_finer_why;                      // why nothing happened, if nothing did
    std::vector<std::string> m_finer_bands;       // the actual z0-z1 of each band, for reading off

    // Wipes every half-height range this tool owns and rebuilds them from
    // whichever blends currently have finer_layers set. Rebuild rather than
    // add/remove, so the ranges can never drift out of step with the flags.
    void rebuild_finer_layer_ranges();

    // Invalidate the slicing step after the ranges move, or the slicer keeps
    // the layers it already has and the change never reaches the G-code.
    void notify_layer_ranges_changed(const ModelObject *mo);

    // BBS
    void update_triangle_selectors_colors();
    void init_extruders_data();
    
    // Filament remapping methods
    void remap_filament_assignments();
    void render_filament_remap_ui(float window_width, float max_tooltip_width, float scale);
    // ORCA: Helper to update the cache of used filaments
    void update_used_filaments();

    // This map holds all translated description texts, so they can be easily referenced during layout calculations
    // etc. When language changes, GUI is recreated and this class constructed again, so the change takes effect.
    std::map<std::string, wxString> m_desc;

    // Contains all shortcuts in the format of {shortcut, description}, e.g. {alt + _L("Left mouse button"), _L("Part_selection")}
    std::vector<std::pair<wxString, wxString>> m_shortcuts_brush;
    // Contains all shortcuts in the format of {shortcut, description}, e.g. {alt + _L("Left mouse button"), _L("Part_selection")}
    std::vector<std::pair<wxString, wxString>> m_shortcuts_bucket_fill;
    // Contains all shortcuts in the format of {shortcut, description}, e.g. {alt + _L("Left mouse button"), _L("Part_selection")}
    std::vector<std::pair<wxString, wxString>> m_shortcuts_gap_fill;
};

} // namespace Slic3r


#endif // slic3r_GLGizmoMmuSegmentation_hpp_
