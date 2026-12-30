/* SPDX-License-Identifier: GPL-3.0-only */
/* Dialogs and sheets: what has to be answered before going on. */
#include "pages.h"

enum { CLOSE = ID_MODAL + 10000, NAME };

static void dialog(Gallery *g, VulkUI *ui)
{
        static const char text[] = "Everything behind a dialog stops reacting "
                                   "until it is closed. A tap outside also "
                                   "closes it.";
        const VulkUITheme *t = vulkui_theme(ui);
        float width = vulkui_dp(ui, 352), inner;
        VulkUIRect r, button;

        inner = vulkui_current_frame(ui)->width - vulkui_dp(ui, 96);
        if (inner > width)
                inner = width;
        if (!vulkui_modal_begin(
                    ui, ID_MODAL, VULKUI_DIALOG, width,
                    vulkui_paragraph_height(ui, VULKUI_BODY_MEDIUM, inner,
                                            text) +
                            vulkui_dp(ui, 48 + 24 + VULKUI_BUTTON_HEIGHT),
                    &r)) {
                g->showing = NOTHING;
                return;
        }
        vulkui_text(ui, VULKUI_HEADLINE_SMALL, r.x, r.y + vulkui_dp(ui, 26),
                    t->on_surface, "Dialog", false);
        vulkui_paragraph(ui, VULKUI_BODY_MEDIUM, r.x, r.y + vulkui_dp(ui, 48),
                         r.w, t->on_surface_variant, text);
        button = r;
        button.h = vulkui_dp(ui, VULKUI_BUTTON_HEIGHT);
        button.y = r.y + r.h - button.h;
        if (vulkui_button(ui, CLOSE, button, "Close", VULKUI_PRIMARY, true))
                g->showing = NOTHING;
        vulkui_modal_end(ui);
}

static void sheet(Gallery *g, VulkUI *ui)
{
        float field = vulkui_dp(ui, VULKUI_TEXT_FIELD_HEIGHT);
        float button = vulkui_dp(ui, VULKUI_BUTTON_HEIGHT);
        VulkUIColumn c;
        VulkUIRect r;

        if (!vulkui_modal_begin(ui, ID_MODAL, VULKUI_SHEET, vulkui_dp(ui, 520),
                                field + vulkui_dp(ui, 12) + button, &r)) {
                g->showing = NOTHING;
                return;
        }
        c = (VulkUIColumn){ r.x, r.y, r.w, vulkui_dp(ui, 12) };
        vulkui_text_field(ui, NAME, vulkui_next(&c, field), g->name,
                          sizeof g->name,
                          &(VulkUITextField){ .label = "Name" });
        if (vulkui_button(ui, CLOSE, vulkui_next(&c, button), "Done",
                          VULKUI_PRIMARY, true))
                g->showing = NOTHING;
        vulkui_modal_end(ui);
}

void draw_modal(Gallery *g, VulkUI *ui)
{
        M3Answer answer = M3_WAITING;

        switch (g->showing) {
        case NOTHING:
                break;
        case DIALOG:
                dialog(g, ui);
                break;
        case SHEET:
                sheet(g, ui);
                break;
        case ALERT:
                answer = m3_alert(
                        ui, ID_MODAL,
                        &(M3Alert){ .icon = VULKUI_ICON_DELETE,
                                    .title = "Delete the album?",
                                    .text = "The photos in it stay in the "
                                            "library.",
                                    .confirm = "Delete",
                                    .dismiss = "Cancel" });
                break;
        case DATE:
                answer = m3_date_dialog(
                        ui, ID_MODAL, &g->date,
                        &(M3DatePicker){ .today = { 2025, 8, 21 } });
                break;
        case TIME:
                answer = m3_time_dialog(ui, ID_MODAL, &g->time, NULL);
                break;
        }
        if (answer != M3_WAITING)
                g->showing = NOTHING;
}
