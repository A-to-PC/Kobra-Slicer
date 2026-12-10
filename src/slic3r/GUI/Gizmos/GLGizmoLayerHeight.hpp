///|/ Copyright (c) 2026 Jason Manning / A to PC
///|/
///|/ Paint finer layers onto a region. Texture, not colour.
///|/
///|/ Kobra Slicer is released under the terms of the AGPLv3 or higher
///|/
#ifndef slic3r_GLGizmoLayerHeight_hpp_
#define slic3r_GLGizmoLayerHeight_hpp_

#include "GLGizmoPainterBase.hpp"

#include <map>
#include <string>

namespace Slic3r::GUI {

// ---------------------------------------------------------------------------
// FINER LAYERS, NO COLOUR.
//
// Paint the top of a dome, a face, any surface where the layer lines show,
// and that region prints at a fraction of the layer height. Nothing about
// colour changes and no second filament is involved, so this is as useful on
// a single-filament machine as on a four-head one -- more so, because a
// single-colour print has no other way to smooth a shallow curve.
//
// A CHANNEL OF ITS OWN, like seams and supports. The first attempt reused the
// blend ids instead: a "blend" of one filament with itself, painted with the
// colour tool. It fails for a reason that was there from the start -- painting
// a filament id IS choosing a filament, so everything painted came out in that
// filament's colour, and black hair painted for finer layers printed skin
// pink. No id means "leave the colour alone". That is what a separate channel
// is for, and it is why seam and support painting tint nothing either.
// ---------------------------------------------------------------------------
class GLGizmoLayerHeight : public GLGizmoPainterBase
{
public:
    GLGizmoLayerHeight(GLCanvas3D &parent, const std::string &icon_filename, unsigned int sprite_id);

    void render_painter_gizmo() override;

    // Unlike the colour painter this is worth opening with a single filament:
    // that is the case it exists for.
    bool on_is_activable() const override;

protected:
    void             on_set_state() override;
    void             on_render_input_window(float x, float y, float bottom_limit) override;
    std::string      on_get_name() const override;
    PainterGizmoType get_painter_type() const override;

    EnforcerBlockerType get_left_button_state_type()  const override { return EnforcerBlockerType::ENFORCER; }
    EnforcerBlockerType get_right_button_state_type() const override { return EnforcerBlockerType::NONE; }

    wxString handle_snapshot_action_name(bool shift_down, Button button_down) const override;

    std::string get_gizmo_entering_text()  const override { return _u8L("Entering finer layers"); }
    std::string get_gizmo_leaving_text()   const override { return _u8L("Leaving finer layers"); }
    std::string get_action_snapshot_name() const override { return _u8L("Paint-on finer layers"); }

    static const constexpr float CursorRadiusMin = 0.05f; // cannot be zero
    const float get_cursor_radius_min() const override { return CursorRadiusMin; }

private:
    bool on_init() override;
    void update_model_object() override;
    void update_from_model_object(bool first_update = false) override;
    void on_opening() override {}
    void on_shutdown() override;

    int m_fraction = 2;   // painted areas print at layer_height / this

    std::map<std::string, wxString> m_desc;
};

} // namespace Slic3r::GUI

#endif // slic3r_GLGizmoLayerHeight_hpp_
