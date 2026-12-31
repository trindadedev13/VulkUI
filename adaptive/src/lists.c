/* SPDX-License-Identifier: GPL-3.0-only */
/* Lists, and what happens to them. */
#include <math.h>

#include "adaptive.h"

#define ROW 56 /* dp, in Material 3 */
#define ROW_GAP 2

VulkUIRows vulkui_rows_begin(VulkUI *ui, VulkUIColumn *c, const char *header,
                             int n)
{
        VulkUIRows rows = { .n = n };
        VulkUIRect r;

        if (vulkui_is_glass(ui)) {
                rows.area = glass_group(ui, c, header, n);
                return rows;
        }
        if (header) {
                r = vulkui_next(c, vulkui_dp(ui, 32));
                r.x += vulkui_dp(ui, 16);
                r.w -= vulkui_dp(ui, 32);
                vulkui_label(ui, VULKUI_TITLE_SMALL, r, VULKUI_LEFT,
                             vulkui_theme(ui)->primary, header, false);
        }
        rows.area =
                vulkui_next(c, vulkui_dp(ui, ROW) * (float)n +
                                       vulkui_dp(ui, ROW_GAP) * (float)(n - 1));
        return rows;
}

static bool material_row(VulkUI *ui, VulkUIID id, VulkUIRows *rows, int i,
                         const VulkUIRowLook *o)
{
        M3State *m = m3_state(ui);
        float h = vulkui_dp(ui, ROW), step = h + vulkui_dp(ui, ROW_GAP);
        VulkUIRect r = { rows->area.x, rows->area.y + step * (float)i,
                         rows->area.w, h },
                   end = { 0 };
        M3ListItem look = { .trailing = o->detail,
                            .icon = o->icon,
                            .index = i,
                            .count = rows->n };
        VulkUIColor text = 0, icon = 0;
        bool clicked;

        if (o->toggle) {
                look.space = 52;
                look.space_at = &end;
        }
        /* its options have no colors */
        if (m) {
                text = m->theme.on_surface;
                icon = m->theme.on_surface_variant;
                if (o->destructive)
                        m->theme.on_surface = m->theme.error;
                if (o->icon_color && !o->detail)
                        m->theme.on_surface_variant = o->icon_color;
        }
        clicked = m3_list_item(ui, id, r, o->title, &look);
        if (m) {
                m->theme.on_surface = text;
                m->theme.on_surface_variant = icon;
        }
        if (!o->toggle)
                return clicked;
        if (clicked)
                *o->toggle = !*o->toggle;
        return m3_switch(ui, vulkui_sub_id(id, 9), end, o->toggle, NULL) ||
               clicked;
}

bool vulkui_row(VulkUI *ui, VulkUIID id, VulkUIRows *rows,
                const VulkUIRowLook *o)
{
        int i = rows->i++;
        VulkUIRect end;
        GlassRow look = { .icon = o->icon,
                          .icon_back = o->icon_color,
                          .title = o->title,
                          .detail = o->detail,
                          .arrow = o->opens,
                          .destructive = o->destructive };
        bool clicked;

        if (i >= rows->n)
                return false;
        if (!vulkui_is_glass(ui))
                return material_row(ui, id, rows, i, o);
        if (!look.icon_back)
                look.icon_back = glass_theme(ui)->accent;
        if (o->toggle)
                look.end = &end;
        clicked = glass_row(ui, id, rows->area, i, rows->n, &look);
        /* there only the switch itself is touched */
        return o->toggle ?
                       glass_switch(ui, vulkui_sub_id(id, 9), end, o->toggle) :
                       clicked;
}

/* These have nothing of Material 3 but the colors, which are the ones of the
 * theme. */

void vulkui_divider(VulkUI *ui, VulkUIRect r)
{
        m3_divider(ui, r);
}

void vulkui_badge(VulkUI *ui, VulkUIRect icon, const char *text)
{
        m3_badge(ui, icon, text);
}

int vulkui_swipe(VulkUI *ui, VulkUIID id, VulkUIRect *row)
{
        M3Swipe s = m3_swipe(ui, id, row, NULL);

        return s == M3_SWIPED_LEFT ? -1 : s == M3_SWIPED_RIGHT;
}

VulkUISlides vulkui_carousel(VulkUI *ui, VulkUIID id, VulkUIRect r, int n)
{
        /* the ones of Apple do not change their size */
        return m3_carousel(ui, id, r, n,
                           &(M3Carousel){ .style = vulkui_is_glass(ui) ?
                                                           M3_UNCONTAINED :
                                                           M3_MULTI_BROWSE });
}

bool vulkui_next_slide(VulkUI *ui, VulkUISlides *s)
{
        return m3_next_slide(ui, s);
}

/* with M3Widgets.refresh */
bool vulkui_pull_to_refresh(VulkUI *ui, VulkUIID id, VulkUIRect area,
                            VulkUIID list, bool *refreshing)
{
        return m3_pull_to_refresh(ui, id, area, list, refreshing, NULL);
}

void adaptive_refresh(VulkUI *ui, VulkUIRect r, float part)
{
        VulkUIMark mark = vulkui_mark(ui);
        float size = vulkui_dp(ui, 28);

        glass_spinner(ui, vulkui_middle(r, size, size));
        vulkui_change(ui, mark,
                      &(VulkUIChange){ .fade = 1 - vulkui_clamp(part, 0, 1) });
}

/* ---- waiting ---- */

void vulkui_progress(VulkUI *ui, VulkUIID id, VulkUIRect r, float value)
{
        if (!vulkui_is_glass(ui))
                m3_linear_progress(ui, id, r,
                                   value < 0 ? M3_INDETERMINATE : value, NULL);
        else if (value < 0) /* it has no bar for that */
                vulkui_spinner(ui, id, r);
        else
                glass_progress(ui, r, value);
}

void vulkui_spinner(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        bool glass = vulkui_is_glass(ui);
        float size = fminf(vulkui_dp(ui, glass ? 28 : 40), fminf(r.w, r.h));

        r = vulkui_middle(r, size, size);
        if (glass)
                glass_spinner(ui, r);
        else
                m3_circular_progress(ui, id, r, M3_INDETERMINATE, NULL);
}
