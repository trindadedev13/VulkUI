/* SPDX-License-Identifier: GPL-3.0-only */
/* The page and what goes around it: bars, navigation and the drawer. */
#include <math.h>

#include "adaptive.h"

#define BAR_ACTIONS 3
/* dp, the width of the screen where the places go to its side: the classes of
 * Compose. The panel of glass is wider, and needs more. */
#define RAIL_FROM 600
#define PANEL_FROM 840
#define PANEL 232

static bool on_the_side(const VulkUI *ui)
{
        return ui->frame.width >=
               vulkui_dp(ui, vulkui_is_glass(ui) ? PANEL_FROM : RAIL_FROM);
}

float vulkui_navigation_bar_width(const VulkUI *ui)
{
        if (!on_the_side(ui))
                return 0;
        return vulkui_dp(ui, vulkui_is_glass(ui) ? PANEL + 8 : 80);
}

VulkUIRect vulkui_page_area(const VulkUI *ui, bool navigation)
{
        VulkUIRect r = { 0, 0, ui->frame.width, ui->frame.height };

        if (!navigation) {
                r.h -= ui->frame.inset_bottom;
                return r;
        }
        r.x = vulkui_navigation_bar_width(ui);
        r.w -= r.x;
        r.h -= vulkui_navigation_bar_height(ui);
        return r;
}

static VulkUIRect area_of(const VulkUI *ui, const VulkUIPage *o)
{
        VulkUIRect r = vulkui_page_area(ui, o->navigation);

        r.h = ui->frame.height; /* the list goes under what is there */
        return r;
}

static M3AppBar material_bar(VulkUIID id, const VulkUIPage *o,
                             M3Item actions[ADAPTIVE_ITEMS])
{
        int n = o->n < BAR_ACTIONS ? o->n : BAR_ACTIONS;

        return (M3AppBar){ .style = M3_BAR_LARGE,
                           .list = id,
                           .icon = o->back ? VULKUI_ICON_ARROW_BACK : 0,
                           .actions = actions,
                           .n = adaptive_m3_items(actions, o->actions, n) };
}

/* it is gone when the small one is in the bar */
static void draw_title(VulkUI *ui, VulkUIID id, VulkUIColumn *c,
                       const char *title)
{
        float gone = vulkui_scroll_offset(ui, id, NULL) / vulkui_dp(ui, 1);
        VulkUIMark mark = vulkui_mark(ui);

        glass_large_title(ui, c, title);
        vulkui_change(ui, mark,
                      &(VulkUIChange){
                              .fade = vulkui_clamp((gone - 12) / 28, 0, 1) });
}

VulkUIColumn vulkui_page_begin(VulkUI *ui, VulkUIID id, const VulkUIPage *o)
{
        VulkUIRect area = area_of(ui, o);
        float margin = vulkui_dp(ui, 16), gap = vulkui_dp(ui, 12);
        M3Item actions[ADAPTIVE_ITEMS];
        M3AppBar bar;
        VulkUIColumn c;
        bool glass = vulkui_is_glass(ui);

        if (area.w > vulkui_dp(ui, 600))
                margin = floorf((area.w - vulkui_dp(ui, 568)) / 2);
        bar = material_bar(id, o, actions);
        if (!glass)
                area = m3_app_bar_page(ui, area, &bar);
        c = vulkui_scroll_begin(ui, id, area, gap);
        c.x += margin;
        c.w -= 2 * margin;
        if (glass) {
                c.y += glass_top_bar_height(ui);
                if (o->title)
                        draw_title(ui, id, &c, o->title);
        } else {
                c.y += m3_app_bar_space(ui, &bar);
        }
        return c;
}

int vulkui_page_end(VulkUI *ui, VulkUIID id, VulkUIColumn *c,
                    const VulkUIPage *o)
{
        VulkUIRect area = area_of(ui, o);
        VulkUIID bar_id = vulkui_sub_id(id, 1);
        GlassItem glass[ADAPTIVE_ITEMS];
        M3Item actions[ADAPTIVE_ITEMS];
        M3AppBar bar;

        c->y += vulkui_dp(ui, 12);
        c->y += o->navigation ? vulkui_navigation_bar_height(ui) :
                                ui->frame.inset_bottom;
        vulkui_scroll_end(ui, id, c);
        if (vulkui_is_glass(ui)) {
                int n = o->n < BAR_ACTIONS ? o->n : BAR_ACTIONS;

                n = adaptive_glass_items(glass, o->actions, n);
                return glass_top_bar(
                        ui, bar_id,
                        &(GlassTopBar){
                                .title = o->title,
                                .back = o->back ?
                                                VULKUI_ICON_ARROW_BACK_IOS_NEW :
                                                0,
                                .actions = glass,
                                .n = n,
                                .list = id,
                                .left = area.x }); /* GLASS_BACK is VULKUI_BACK */
        }
        bar = material_bar(id, o, actions);
        return m3_app_bar(ui, bar_id, area, o->title ? o->title : "", &bar);
}

/* ---- navigation ---- */

/* in glass it floats over the keyboard, where there is no space for it */
static bool is_typing(const VulkUI *ui)
{
        return ui->frame.inset_keyboard > ui->frame.inset_bottom;
}

float vulkui_navigation_bar_height(const VulkUI *ui)
{
        if (on_the_side(ui))
                return ui->frame.inset_bottom;
        if (vulkui_is_glass(ui))
                return is_typing(ui) ? ui->frame.inset_bottom :
                                       glass_tab_bar_height(ui);
        return m3_navigation_bar_height(ui, NULL);
}

static bool draw_panel(VulkUI *ui, VulkUIID id, const VulkUIItem *items, int n,
                       int *selected)
{
        VulkUIRect r = { 0, 0, vulkui_dp(ui, PANEL), ui->frame.height };
        VulkUIColumn c = { .x = vulkui_dp(ui, 14),
                           .y = ui->frame.inset_top + vulkui_dp(ui, 20) };
        int i, old = *selected;

        c.w = r.w - c.x - vulkui_dp(ui, 8);
        adaptive_drawer_panel(ui, r);
        for (i = 0; i < n; ++i) {
                VulkUIItem item = items[i];

                item.on = i == old;
                if (vulkui_drawer_item(ui, vulkui_sub_id(id, (uint32_t)i + 1),
                                       vulkui_next(&c, vulkui_dp(ui, 52)),
                                       &item))
                        *selected = i;
        }
        return *selected != old;
}

bool vulkui_navigation_bar(VulkUI *ui, VulkUIID id, const VulkUIItem *items,
                           int n, int *selected)
{
        VulkUIRect area = { 0, 0, ui->frame.width, ui->frame.height };
        GlassItem glass[ADAPTIVE_ITEMS];
        M3Item material[ADAPTIVE_ITEMS];
        int clicked;

        if (vulkui_is_glass(ui)) {
                if (on_the_side(ui))
                        return draw_panel(ui, id, items, n, selected);
                if (is_typing(ui))
                        return false;
                n = adaptive_glass_items(glass, items, n);
                return glass_tab_bar(ui, id,
                                     &(GlassTabBar){ .items = glass, .n = n },
                                     selected);
        }
        n = adaptive_m3_items(material, items, n);
        clicked = on_the_side(ui) ? m3_navigation_rail(ui, id, area, material,
                                                       n, *selected, NULL) :
                                    m3_navigation_bar(ui, id, area, material, n,
                                                      *selected, NULL);
        if (clicked < 0 || clicked == *selected)
                return false;
        *selected = clicked;
        return true;
}

/* ---- the drawer ---- */

/* with its panel: M3Widgets.drawer_panel */
bool vulkui_drawer_begin(VulkUI *ui, VulkUIID id, bool *open,
                         VulkUIColumn *content)
{
        return m3_drawer_begin(ui, id, open, content);
}

void vulkui_drawer_end(VulkUI *ui)
{
        m3_drawer_end(ui);
}

void adaptive_drawer_panel(VulkUI *ui, VulkUIRect r)
{
        float gap = vulkui_dp(ui, 6);

        r.y += gap;
        r.h -= 2 * gap;
        r.x += gap;
        r.w -= gap;
        glass_surface(ui, r, vulkui_dp(ui, 34), GLASS_REGULAR);
}

bool vulkui_drawer_item(VulkUI *ui, VulkUIID id, VulkUIRect r,
                        const VulkUIItem *item)
{
        const GlassTheme *t = glass_theme(ui);
        M3Item material;
        VulkUIColor color;
        float icon = vulkui_dp(ui, 24), held;
        VulkUIRect in;
        bool clicked;

        if (!vulkui_is_glass(ui)) {
                adaptive_m3_items(&material, item, 1);
                return m3_drawer_item(ui, id, r, &material);
        }
        clicked = vulkui_clicked(ui, id, r) && !item->disabled;
        held = vulkui_spring(ui, id, PART_PRESS,
                             item->on || vulkui_is_held(ui, id) ? 1 : 0,
                             VULKUI_SPRING_FLAT);
        r = vulkui_middle(r, r.w, fminf(r.h, vulkui_dp(ui, 48)));
        vulkui_draw_rect(ui, r, r.h / 2, vulkui_faded(t->fill, held));
        color = item->disabled    ? t->tertiary :
                item->destructive ? t->red :
                item->on          ? t->accent :
                                    t->label;
        in = (VulkUIRect){ r.x + vulkui_dp(ui, 16), r.y,
                           r.w - vulkui_dp(ui, 32), r.h };
        if (item->icon) {
                vulkui_icon_at(ui,
                               item->icon | (item->on ? VULKUI_ICON_FILLED : 0),
                               in.x + icon / 2, r.y + r.h / 2, icon, 0,
                               item->on || item->disabled || item->destructive ?
                                       color :
                                       t->accent);
                in.x += icon + vulkui_dp(ui, 12);
                in.w -= icon + vulkui_dp(ui, 12);
        }
        if (item->badge) {
                vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_RIGHT,
                             t->secondary, item->badge, false);
                in.w -= vulkui_text_width(ui, VULKUI_GLASS_BODY, item->badge) +
                        vulkui_dp(ui, 8);
        }
        vulkui_label(ui, VULKUI_GLASS_BODY, in, VULKUI_LEFT, color, item->label,
                     item->on);
        return clicked;
}
