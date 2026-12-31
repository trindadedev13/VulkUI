/* SPDX-License-Identifier: GPL-3.0-only */
/* A page that is of Liquid Glass or of Material 3. Nothing here asks which. */
#include "form.h"

enum {
        ID_LIST = 1,
        ID_LOOK,
        ID_CARD,
        ID_NAME,
        ID_BACKUP,
        ID_QUALITY,
        ID_PLAN, /* and the one after it */
        ID_SAVE = 10,
        ID_MORE,
        ID_ERASE,
        ID_OFF,
        ID_SHEET,
        ID_SHEET_DONE,
        ID_DIALOG,
        ID_CANCEL,
        ID_CONFIRM
};

static void title(VulkUI *ui, VulkUIColumn *c, const char *text)
{
        vulkui_label(ui, VULKUI_TITLE_LARGE, vulkui_next(c, vulkui_dp(ui, 32)),
                     VULKUI_LEFT, vulkui_theme(ui)->on_surface, text, true);
}

static void draw_card(Form *f, VulkUI *ui, VulkUIColumn *page)
{
        VulkUIColumn c =
                vulkui_card_begin(ui, ID_CARD, page, vulkui_dp(ui, 12));

        vulkui_text_field(ui, ID_NAME, vulkui_next(&c, vulkui_dp(ui, 56)),
                          f->name, sizeof f->name,
                          &(VulkUITextField){ .label = "Name of the album" });
        vulkui_switch(ui, ID_BACKUP, vulkui_next(&c, vulkui_dp(ui, 48)),
                      "Backup", &f->backup);
        vulkui_slider(ui, ID_QUALITY, vulkui_next(&c, vulkui_dp(ui, 48)),
                      &f->quality);
        vulkui_card_end(ui, ID_CARD, page, &c);
}

static void draw_over(Form *f, VulkUI *ui)
{
        float h = vulkui_dp(ui, VULKUI_BUTTON_HEIGHT), gap = vulkui_dp(ui, 12);
        float width = vulkui_dp(ui, 320);
        VulkUIRect r;
        VulkUIColumn c;

        if (f->sheet) {
                f->sheet = vulkui_modal_begin(ui, ID_SHEET, VULKUI_SHEET, width,
                                              2 * h + gap, &r);
                if (f->sheet) {
                        c = (VulkUIColumn){ r.x, r.y, r.w, gap };
                        title(ui, &c, "Saved");
                        c.y = r.y + h + gap;
                        if (vulkui_button(ui, ID_SHEET_DONE, vulkui_next(&c, h),
                                          "Done", VULKUI_PRIMARY, true))
                                f->sheet = false;
                        vulkui_modal_end(ui);
                }
        }
        if (f->dialog) {
                f->dialog = vulkui_modal_begin(ui, ID_DIALOG, VULKUI_DIALOG,
                                               width, 2 * h + gap, &r);
                if (f->dialog) {
                        c = (VulkUIColumn){ r.x, r.y, r.w, gap };
                        title(ui, &c, "Erase the album?");
                        c.y = r.y + h + gap;
                        r = vulkui_next(&c, h);
                        if (vulkui_button(ui, ID_CANCEL,
                                          vulkui_split(r, 0, 2, gap), "Cancel",
                                          VULKUI_NORMAL, true))
                                f->dialog = false;
                        if (vulkui_button(ui, ID_CONFIRM,
                                          vulkui_split(r, 1, 2, gap), "Erase",
                                          VULKUI_DANGER, true)) {
                                f->erased = true;
                                f->dialog = false;
                        }
                        vulkui_modal_end(ui);
                }
        }
}

void form_draw(Form *f, VulkUI *ui)
{
        static const char *const looks[] = { "System", "Material", "Glass" };
        static const char *const plans[][2] = {
                { "Only here", "The photos stay in this device" },
                { "Everywhere", "They go to all of your devices" }
        };
        const VulkUIFrame *frame = vulkui_current_frame(ui);
        float gap = vulkui_dp(ui, 12), h = vulkui_dp(ui, VULKUI_BUTTON_HEIGHT);
        float w = frame->width - 2 * vulkui_dp(ui, 16);
        VulkUIRect area = { 0, 0, w, frame->height }, r;
        VulkUIColumn c;
        int i;

        /* A real program only needs vulkui_adaptive(ui, NULL). */
        vulkui_adaptive(ui, &(VulkUIAdaptive){ .look = (VulkUILook)f->look });

        if (area.w > vulkui_dp(ui, 520))
                area.w = vulkui_dp(ui, 520);
        area.x = (frame->width - area.w) / 2;
        c = vulkui_scroll_begin(ui, ID_LIST, area, gap);
        c.y += frame->inset_top + gap;
        title(ui, &c, "New album");
        f->look = vulkui_segmented(ui, ID_LOOK, vulkui_next(&c, h), looks, 3,
                                   f->look);
        draw_card(f, ui, &c);
        for (i = 0; i < 2; ++i) {
                r = vulkui_next(&c, vulkui_option_height(ui, c.w, plans[i][1]));
                if (vulkui_option(ui, ID_PLAN + (VulkUIID)i, r, plans[i][0],
                                  plans[i][1], f->plan == i, true))
                        f->plan = i;
        }
        if (vulkui_button(ui, ID_SAVE, vulkui_next(&c, h), "Save",
                          VULKUI_PRIMARY, true)) {
                ++f->saved;
                f->sheet = true;
        }
        r = vulkui_next(&c, h);
        vulkui_button(ui, ID_MORE, vulkui_split(r, 0, 2, gap), "More",
                      VULKUI_NORMAL, true);
        if (vulkui_button(ui, ID_ERASE, vulkui_split(r, 1, 2, gap), "Erase...",
                          VULKUI_DANGER, true))
                f->dialog = true;
        vulkui_button(ui, ID_OFF, vulkui_next(&c, h), "Not now", VULKUI_NORMAL,
                      false);
        c.y += frame->inset_bottom;
        vulkui_scroll_end(ui, ID_LIST, &c);
        draw_over(f, ui);
}
