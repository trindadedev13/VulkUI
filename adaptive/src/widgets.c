/* SPDX-License-Identifier: GPL-3.0-only */
/* The widgets of md3.h that are not of Material there, but only short, made with
 * the ones of glass.h. */
#include <math.h>

#include "adaptive.h"

/* in a sheet or in a dialog, that are already glass */
static bool on_glass(const VulkUI *ui)
{
        return ui->layer >= 0;
}

static void draw_middle(VulkUI *ui, VulkUIRect r, VulkUIIcon icon,
                        const char *label, VulkUIColor color)
{
        if (icon)
                vulkui_icon_at(ui, icon, r.x + r.w / 2, r.y + r.h / 2,
                               fminf(vulkui_dp(ui, 22), r.h * 0.6f), 0, color);
        else
                vulkui_label(ui, VULKUI_GLASS_BODY,
                             vulkui_middle(r, fmaxf(0, r.w - r.h / 2), r.h),
                             VULKUI_CENTER, color, label, true);
}

bool adaptive_button(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIIcon icon,
                     const char *label, VulkUIButtonKind kind, bool enabled)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIColor color = kind == VULKUI_DANGER ? t->red : t->label;
        float radius = fminf(r.w, r.h) / 2;
        VulkUIMark mark;
        bool clicked;

        if (!enabled) {
                vulkui_draw_rect(ui, r, radius, t->fill);
                draw_middle(ui, r, icon, label, t->tertiary);
                return false;
        }
        if (kind == VULKUI_PRIMARY)
                return glass_button(ui, id, r, icon, label, GLASS_PROMINENT);
        clicked = vulkui_clicked(ui, id, r);
        mark = vulkui_mark(ui);
        if (on_glass(ui))
                vulkui_draw_rect(ui, r, radius, t->fill);
        else
                glass_surface(ui, r, radius, GLASS_REGULAR);
        glass_glow(ui, id, r, radius);
        draw_middle(ui, r, icon, label, color);
        glass_give(ui, id, mark, r);
        return clicked;
}

static bool button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   VulkUIButtonKind kind, bool enabled)
{
        return adaptive_button(ui, id, r, 0, label, kind, enabled);
}

static int segmented(VulkUI *ui, VulkUIID id, VulkUIRect r,
                     const char *const *labels, int n, int selected)
{
        /* they are not as high as the ones of Material 3 */
        r = vulkui_middle(r, r.w, fminf(r.h, vulkui_dp(ui, 40)));
        glass_segments(ui, id, r, labels, n, &selected);
        return selected;
}

/* a row with a mark at its end; as high as vulkui_option_height() says */
static bool option(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *title,
                   const char *description, bool selected, bool enabled)
{
        const GlassTheme *t = glass_theme(ui);
        float side = vulkui_dp(ui, 17), mark = vulkui_dp(ui, 22);
        float line = vulkui_dp(ui, 22), radius = vulkui_dp(ui, 26);
        float radii[4] = { radius, radius, radius, radius }, held;
        bool clicked = vulkui_clicked(ui, id, r) && enabled;
        VulkUIRect at = { r.x + side, r.y + vulkui_dp(ui, 14),
                          r.w - 2 * side - mark - vulkui_dp(ui, 8), line };

        held = vulkui_spring(ui, id, PART_PRESS,
                             enabled && vulkui_is_held(ui, id) ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        vulkui_draw_smooth(ui, r, radii, t->group, t->group);
        if (held > 0.01f)
                vulkui_draw_smooth(ui, r, radii, vulkui_faded(t->fill, held),
                                   vulkui_faded(t->fill, held));
        vulkui_label(ui, VULKUI_GLASS_BODY, at, VULKUI_LEFT,
                     enabled ? t->label : t->tertiary, title, false);
        if (description)
                vulkui_paragraph(ui, VULKUI_FONT_LABEL, at.x, at.y + line, at.w,
                                 enabled ? t->secondary : t->tertiary,
                                 description);
        if (selected)
                vulkui_icon_at(ui, VULKUI_ICON_CHECK,
                               r.x + r.w - side - mark / 2, r.y + r.h / 2, mark,
                               0, enabled ? t->accent : t->tertiary);
        return clicked;
}

static bool toggle(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   bool *on)
{
        float w = vulkui_dp(ui, GLASS_SWITCH_WIDTH);
        VulkUIRect at = { r.x + r.w - w, r.y, w, r.h };

        r.w -= w + vulkui_dp(ui, 12);
        vulkui_label(ui, VULKUI_GLASS_BODY, r, VULKUI_LEFT,
                     glass_theme(ui)->label, label, false);
        return glass_switch(ui, id, at, on);
}

static bool text_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                       size_t size, const VulkUITextField *o)
{
        /* there is no label over the text here: it is what the field says while
         * it is empty */
        GlassField look = { .flat = true };

        if (o) {
                look.placeholder = o->label ? o->label : o->hint;
                look.input = o->input;
                look.error = o->error;
                look.icon = o->icon;
                look.password = o->password;
                look.lines = o->lines;
        }
        return glass_field(ui, id, r, text, size, &look);
}

/* ---- sheets and dialogs ---- */

static bool dialog(VulkUI *ui, VulkUIID id, float max_width, float height,
                   VulkUIRect *content)
{
        const VulkUIFrame *f = &ui->frame;
        float pad = vulkui_dp(ui, 22);
        float w = fminf(f->width - vulkui_dp(ui, 32),
                        fminf(max_width + 2 * pad, vulkui_dp(ui, 560)));
        float covered = vulkui_spring(ui, id, PART_BOTTOM,
                                      fmaxf(f->inset_bottom, f->inset_keyboard),
                                      VULKUI_SPRING_FLAT);
        float space = f->height - covered - f->inset_top, h = height + 2 * pad;
        VulkUIRect panel = { floorf((f->width - w) / 2),
                             floorf(f->inset_top + fmaxf(0, (space - h) / 2)),
                             w, h };
        VulkUIMemory *m = vulkui_remember(ui, id);

        /* closed in the last frame, that still had its contents: they are what
         * leaves */
        if (m && m->i[0]) {
                m->i[0] = 0;
                if (vulkui_layer_is_old(ui, id))
                        return false;
        }
        if (!vulkui_layer_begin(
                    ui, &(VulkUILayer){ .id = id,
                                        .entrance = ENTER_DIALOG,
                                        .level = LEVEL_MODAL,
                                        .modal = true,
                                        .scrim = glass_theme(ui)->dark ? 0.45f :
                                                                         0.2f,
                                        .panel = panel,
                                        .pivot_x = panel.x + w / 2,
                                        .pivot_y = panel.y + h / 2 }))
                return false;
        if (glass_outside(ui, id, panel)) {
                m = vulkui_remember(ui, id);
                if (m)
                        m->i[0] = 1;
                vulkui_animate(ui);
        }
        glass_surface(ui, panel, vulkui_dp(ui, 34), GLASS_REGULAR);
        *content = vulkui_inset(panel, pad);
        return true;
}

/* vulkui_modal_end() is good for both */
static bool modal_begin(VulkUI *ui, VulkUIID id, VulkUIModal kind,
                        float max_width, float height, VulkUIRect *content)
{
        return kind == VULKUI_SHEET ?
                       glass_sheet_begin(ui, id, height, content) :
                       dialog(ui, id, max_width, height, content);
}

const M3Widgets vulkui_glass_widgets = { .button = button,
                                         .segmented = segmented,
                                         .option = option,
                                         .toggle = toggle,
                                         .slider = glass_slider,
                                         .text_field = text_field,
                                         .modal_begin = modal_begin,
                                         .drawer_panel = adaptive_drawer_panel,
                                         .refresh = adaptive_refresh };
