/* SPDX-License-Identifier: GPL-3.0-only */
/* What goes over the rest. */
#include <math.h>

#include "adaptive.h"

int vulkui_menu(VulkUI *ui, VulkUIID id, VulkUIRect anchor,
                const VulkUIItem *items, int n, bool *open)
{
        GlassItem glass[ADAPTIVE_ITEMS];
        M3Item material[ADAPTIVE_ITEMS];

        if (vulkui_is_glass(ui)) {
                n = adaptive_glass_items(glass, items, n);
                return glass_menu(ui, id, anchor, glass, n, open);
        }
        n = adaptive_m3_items(material, items, n);
        return m3_menu(ui, id, anchor, material, n, open, NULL);
}

VulkUIAnswer vulkui_alert(VulkUI *ui, VulkUIID id, const VulkUIAlert *o)
{
        /* the answers have the same values everywhere */
        if (vulkui_is_glass(ui))
                return (VulkUIAnswer)glass_alert(
                        ui, id,
                        &(GlassAlert){ .title = o->title,
                                       .text = o->text,
                                       .confirm = o->confirm,
                                       .dismiss = o->dismiss,
                                       .destructive = o->destructive });
        return (VulkUIAnswer)m3_alert(
                ui, id,
                &(M3Alert){ .title = o->title,
                            .text = o->text,
                            .confirm = o->confirm ? o->confirm : "OK",
                            .dismiss = o->dismiss });
}

static VulkUIAnswer glass_message(VulkUI *ui, VulkUIID id, VulkUIRect area,
                                  const char *text, const char *action)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_SNACKBAR };
        float side = vulkui_dp(ui, 20), most, w, h, end = 0, left = 4;
        VulkUIMemory *m = vulkui_remember(ui, id);
        VulkUIRect r, in;
        bool clicked = false;

        if (m) {
                if (!vulkui_layer_is_old(ui, id))
                        m->f[0] = 0;
                left -= m->f[0];
                m->f[0] += ui->dt;
        }
        if (action)
                end = vulkui_bold_width(ui, VULKUI_GLASS_BODY, action) +
                      vulkui_dp(ui, 24);
        most = fminf(area.w - 2 * side, vulkui_dp(ui, 560)) - 2 * side - end;
        w = fminf(vulkui_text_width(ui, VULKUI_GLASS_SUBHEADLINE, text) + 1,
                  most);
        in.h = vulkui_lines_height(ui, VULKUI_GLASS_SUBHEADLINE, w, text, false,
                                   0);
        h = fmaxf(vulkui_dp(ui, 50), in.h + vulkui_dp(ui, 28));
        r.w = w + 2 * side + end;
        r = (VulkUIRect){ area.x + (area.w - r.w) / 2,
                          area.y + area.h - vulkui_dp(ui, 12) - h, r.w, h };
        what.panel = r;
        what.pivot_x = r.x + r.w / 2;
        what.pivot_y = r.y + h / 2;
        if (!vulkui_layer_begin(ui, &what))
                return VULKUI_WAITING;
        vulkui_clicked(ui, id, r);
        glass_surface(ui, r, fminf(h / 2, vulkui_dp(ui, 26)), GLASS_REGULAR);
        in = (VulkUIRect){ r.x + side, r.y + (h - in.h) / 2, w, in.h };
        vulkui_lines(ui, VULKUI_GLASS_SUBHEADLINE, in, VULKUI_LEFT, t->label,
                     text, false, 0);
        if (action)
                clicked = glass_text_button(
                        ui, vulkui_sub_id(id, 1),
                        (VulkUIRect){ r.x + r.w - end - side / 2, r.y,
                                      end + side / 2, h },
                        action);
        vulkui_layer_end(ui);
        if (clicked)
                return VULKUI_CONFIRMED;
        if (left <= 0)
                return VULKUI_DISMISSED;
        vulkui_animate_after(ui, left);
        return VULKUI_WAITING;
}

VulkUIAnswer vulkui_message(VulkUI *ui, VulkUIID id, VulkUIRect area,
                            const char *text, const char *action)
{
        if (vulkui_is_glass(ui))
                return glass_message(ui, id, area, text, action);
        return (VulkUIAnswer)m3_snackbar(ui, id, area, text,
                                         &(M3Snackbar){ .action = action });
}

/* the one of macOS is also a small box with a text */
void vulkui_tooltip(VulkUI *ui, VulkUIID widget, VulkUIRect anchor,
                    const char *text)
{
        m3_tooltip(ui, widget, anchor, text);
}

/* the popover of Apple */
static bool popover(VulkUI *ui, VulkUIID id, VulkUIRect anchor,
                    const VulkUIRichTooltip *o, bool *open)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUILayer what = { .id = id,
                             .entrance = ENTER_GROWING,
                             .level = LEVEL_TOOLTIP };
        float pad = vulkui_dp(ui, 18), w, text, title = 0, button = 0;
        VulkUIRect r, in;
        bool clicked = false;

        if (!*open)
                return false;
        w = vulkui_text_width(ui, VULKUI_GLASS_SUBHEADLINE, o->text);
        if (o->title) {
                w = fmaxf(w,
                          vulkui_bold_width(ui, VULKUI_GLASS_BODY, o->title));
                title = vulkui_line_height(ui, VULKUI_GLASS_BODY) +
                        vulkui_dp(ui, 4);
        }
        if (o->action) {
                w = fmaxf(w,
                          vulkui_bold_width(ui, VULKUI_GLASS_BODY, o->action));
                button = vulkui_dp(ui, 40);
        }
        w = vulkui_clamp(w + 1, vulkui_dp(ui, 60),
                         fminf(vulkui_dp(ui, 300),
                               ui->frame.width - vulkui_dp(ui, 16) - 2 * pad));
        text = vulkui_lines_height(ui, VULKUI_GLASS_SUBHEADLINE, w, o->text,
                                   false, 0);
        r = m3_next_to(ui, anchor, w + 2 * pad,
                       title + text + button + 2 * pad -
                               (o->action ? vulkui_dp(ui, 6) : 0),
                       vulkui_dp(ui, 8));
        what.panel = r;
        what.pivot_x = anchor.x + anchor.w / 2;
        what.pivot_y = r.y < anchor.y ? r.y + r.h : r.y;
        if (!vulkui_layer_begin(ui, &what))
                return false;
        vulkui_clicked(ui, id, r);
        glass_surface(ui, r, vulkui_dp(ui, 24), GLASS_REGULAR);
        in = (VulkUIRect){ r.x + pad, r.y + pad, w, title };
        if (o->title)
                vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_LEFT, t->label,
                             o->title, true);
        in.y += title;
        in.h = text;
        vulkui_lines(ui, VULKUI_GLASS_SUBHEADLINE, in, VULKUI_LEFT,
                     o->title ? t->secondary : t->label, o->text, false, 0);
        if (o->action) {
                in.w = vulkui_bold_width(ui, VULKUI_GLASS_BODY, o->action) + 1;
                in.y += text + vulkui_dp(ui, 2);
                in.h = button;
                clicked = glass_text_button(ui, vulkui_sub_id(id, 1), in,
                                            o->action);
        }
        /* a tap anywhere else closes it, and still does what it does */
        if (clicked || (vulkui_layer_is_old(ui, id) && ui->real.pressed &&
                        !vulkui_touches(ui, r)))
                *open = false;
        vulkui_layer_end(ui);
        return clicked;
}

bool vulkui_rich_tooltip(VulkUI *ui, VulkUIID id, VulkUIRect anchor,
                         const VulkUIRichTooltip *o, bool *open)
{
        if (vulkui_is_glass(ui))
                return popover(ui, id, anchor, o, open);
        return m3_rich_tooltip(ui, id, anchor,
                               &(M3RichTooltip){ .title = o->title,
                                                 .text = o->text,
                                                 .action = o->action },
                               open);
}
