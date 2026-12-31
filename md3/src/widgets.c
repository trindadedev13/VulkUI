/* SPDX-License-Identifier: GPL-3.0-only */
/* The short way to the most common components of Material 3: with a label, and
 * nothing to choose. Another module can draw them: see M3Widgets. */
#include "m3.h"

bool vulkui_button(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   VulkUIButtonKind kind, bool enabled)
{
        const M3Widgets *other = m3_widgets(ui);
        M3Button look = { .style = kind == VULKUI_PRIMARY ? M3_FILLED :
                                                            M3_TONAL,
                          .disabled = !enabled };

        if (other)
                return other->button(ui, id, r, label, kind, enabled);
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
        const M3Widgets *other = m3_widgets(ui);
        int clicked;

        if (other)
                return other->segmented(ui, id, r, labels, n, selected);
        clicked = m3_button_group(ui, id, r, &group);
        return clicked >= 0 ? clicked : selected;
}

/* ---- option ---- */

#define OPTION_PADDING 14 /* dp */
#define OPTION_MARK 22 /* the circle */
#define OPTION_TITLE 22
#define OPTION_RADIUS 16

static float option_text_width(const VulkUI *ui, float width)
{
        return width - vulkui_dp(ui, 3 * OPTION_PADDING + OPTION_MARK);
}

float vulkui_option_height(VulkUI *ui, float width, const char *description)
{
        float h = vulkui_dp(ui, 2 * OPTION_PADDING + OPTION_TITLE);

        if (description)
                h += vulkui_paragraph_height(ui, VULKUI_FONT_LABEL,
                                             option_text_width(ui, width),
                                             description);
        return h;
}

bool vulkui_option(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *title,
                   const char *description, bool selected, bool enabled)
{
        const VulkUITheme *t = vulkui_theme(ui);
        const M3Widgets *other = m3_widgets(ui);
        bool clicked, muted = ui->muted;
        float pad = vulkui_dp(ui, OPTION_PADDING);
        float mark = vulkui_dp(ui, OPTION_MARK), w = option_text_width(ui, r.w);
        float tx = r.x + 2 * pad + mark;
        M3Surface s = { .container = selected ? t->secondary_container :
                                                t->surface_container_highest,
                        .content = selected ? t->on_secondary_container :
                                              t->on_surface,
                        .outline = t->primary,
                        .border = selected ? vulkui_dp(ui, 2) : 0,
                        .disabled = !enabled };
        VulkUIRect circle = { r.x + pad, r.y + pad, mark, mark };
        VulkUIColor text = s.content, about = t->on_surface_variant;

        if (other)
                return other->option(ui, id, r, title, description, selected,
                                     enabled);
        clicked = vulkui_clicked(ui, id, r) && enabled;
        if (!enabled) {
                text = vulkui_faded(t->on_surface, M3_DISABLED);
                about = vulkui_faded(about, M3_DISABLED);
        }
        m3_round_surface(ui, id, r, vulkui_dp(ui, OPTION_RADIUS), &s);
        vulkui_input_mute(ui, true); /* only the card sees the finger */
        m3_radio_button(ui, vulkui_sub_id(id, 1), circle, selected,
                        &(M3Toggle){ .disabled = !enabled });
        vulkui_input_mute(ui, muted);
        vulkui_text_fit(ui, VULKUI_FONT_BUTTON, tx,
                        r.y + pad + vulkui_dp(ui, 17), w, text, title, true);
        if (description)
                vulkui_paragraph(ui, VULKUI_FONT_LABEL, tx,
                                 r.y + pad + vulkui_dp(ui, OPTION_TITLE), w,
                                 about, description);
        return clicked;
}

bool vulkui_switch(VulkUI *ui, VulkUIID id, VulkUIRect r, const char *label,
                   bool *on)
{
        const M3Widgets *other = m3_widgets(ui);
        float w = vulkui_dp(ui, 52);
        VulkUIRect track = { r.x + r.w - w, r.y, w, r.h }, text = r;

        if (other)
                return other->toggle(ui, id, r, label, on);
        text.w -= w + vulkui_dp(ui, 16);
        vulkui_label(ui, VULKUI_BODY_LARGE, text, VULKUI_LEFT,
                     vulkui_theme(ui)->on_surface, label, false);
        return m3_switch(ui, id, track, on, &(M3Toggle){ .row = r });
}

bool vulkui_slider(VulkUI *ui, VulkUIID id, VulkUIRect r, float *value)
{
        const M3Widgets *other = m3_widgets(ui);

        return other ? other->slider(ui, id, r, value) :
                       m3_slider(ui, id, r, value, NULL);
}

bool vulkui_text_field(VulkUI *ui, VulkUIID id, VulkUIRect r, char *text,
                       size_t size, const VulkUITextField *o)
{
        const M3Widgets *other = m3_widgets(ui);
        M3TextField look = { 0 };

        if (other)
                return other->text_field(ui, id, r, text, size, o);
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
