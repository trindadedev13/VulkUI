/* SPDX-License-Identifier: GPL-3.0-only */
/* The usual widgets: buttons, choices, fields, sheets and dialogs. */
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

bool vulkui_button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   VulkUIButtonKind kind, bool enabled)
{
        M3Button look = { .style = kind == VULKUI_PRIMARY ? M3_FILLED :
                                                            M3_TONAL,
                          .disabled = !enabled };

        if (vulkui_is_glass(ui))
                return adaptive_button(ui, id, r, 0, label, kind, enabled);
        if (kind == VULKUI_DANGER) {
                look.container = vulkui_theme(ui)->error_container;
                look.content = vulkui_theme(ui)->on_error_container;
        }
        return m3_button(ui, id, r, label, &look);
}

int vulkui_segmented(VulkUI *ui, VulkUIID id, VulkUIRect r,
                     const char *const *labels, int n, int selected)
{
        M3ButtonGroup group = { .labels = labels,
                                .n = n,
                                .style = M3_TONAL, /* is seen on a card */
                                .connected = true,
                                .on = selected >= 0 ? 1u << selected : 0 };
        int clicked;

        if (vulkui_is_glass(ui)) {
                /* they are not as high as the ones of Material 3 */
                r = vulkui_middle(r, r.w, fminf(r.h, vulkui_dp(ui, 40)));
                glass_segments(ui, id, r, labels, n, &selected);
                return selected;
        }
        clicked = m3_button_group(ui, id, r, &group);
        return clicked >= 0 ? clicked : selected;
}

float vulkui_option_height(VulkUI *ui, float width, const char *description)
{
        return m3_option_height(ui, width, description);
}

/* a row with a mark at its end; as high as m3_option_height() says */
static bool glass_option(VulkUI *ui, VulkUIID id, VulkUIRect r,
                         const char *title, const char *description,
                         bool selected, bool enabled)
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

bool vulkui_option(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *title,
                   const char *description, bool selected, bool enabled)
{
        return vulkui_is_glass(ui) ? glass_option(ui, id, r, title, description,
                                                  selected, enabled) :
                                     m3_option(ui, id, r, title, description,
                                               selected, !enabled);
}

bool vulkui_switch(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   bool *on)
{
        bool glass = vulkui_is_glass(ui);
        float w = vulkui_dp(ui, glass ? GLASS_SWITCH_WIDTH : 52);
        VulkUIRect row = r;
        VulkUIRect at = { r.x + r.w - w, r.y, w, r.h };

        r.w -= w + vulkui_dp(ui, glass ? 12 : 16);
        vulkui_label(ui, glass ? VULKUI_GLASS_BODY : VULKUI_BODY_LARGE, r,
                     VULKUI_LEFT, vulkui_theme(ui)->on_surface, label, false);
        return glass ? glass_switch(ui, id, at, on) :
                       m3_switch(ui, id, at, on, &(M3Toggle){ .row = row });
}

bool vulkui_slider(VulkUI *ui, VulkUIID id, VulkUIRect r, float *value)
{
        return vulkui_is_glass(ui) ? glass_slider(ui, id, r, value) :
                                     m3_slider(ui, id, r, value, NULL);
}

static bool flat_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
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

bool vulkui_text_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                       size_t size, const VulkUITextField *o)
{
        M3TextField look = { 0 };

        if (vulkui_is_glass(ui))
                return flat_field(ui, id, r, text, size, o);
        if (o) {
                look.label = o->label;
                look.placeholder = o->hint;
                look.input = o->input;
                look.error = o->error;
                look.icon = o->icon;
                look.password = o->password;
                look.lines = o->lines;
        }
        return m3_text_field(ui, id, r, text, size, &look);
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

bool vulkui_modal_begin(VulkUI *ui, VulkUIID id, VulkUIModal kind,
                        float max_width, float height, VulkUIRect *content)
{
        bool sheet = kind == VULKUI_SHEET;

        if (!vulkui_is_glass(ui))
                return m3_modal_begin(ui, id, sheet ? M3_SHEET : M3_DIALOG,
                                      max_width, height, content);
        return sheet ? glass_sheet_begin(ui, id, height, content) :
                       dialog(ui, id, max_width, height, content);
}

void vulkui_modal_end(VulkUI *ui)
{
        m3_modal_end(ui); /* only ends the layer: it is good for both */
}

/* ---- what only takes the colors of the theme ---- */

VulkUIColumn vulkui_card_begin(VulkUI *ui, VulkUIID id, VulkUIColumn *parent,
                               float gap)
{
        return m3_card_begin(ui, id, parent, gap);
}

void vulkui_card_end(VulkUI *ui, VulkUIID id, VulkUIColumn *parent,
                     const VulkUIColumn *card)
{
        m3_card_end(ui, id, parent, card);
}

bool vulkui_scrollbar(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIID list)
{
        return m3_scrollbar(ui, id, r, list);
}

void vulkui_color_picker_set(VulkUIColorPicker *p, uint32_t rgb)
{
        m3_color_picker_set(p, rgb);
}

bool vulkui_color_picker(VulkUI *ui, VulkUIID first, VulkUIRect r,
                         VulkUIColorPicker *p)
{
        return m3_color_picker(ui, first, r, p);
}
