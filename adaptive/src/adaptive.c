/* SPDX-License-Identifier: GPL-3.0-only */
/* Which look, and its theme. */
#include "adaptive.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/em_js.h>

/* an iPad says that it is a Mac */
EM_JS(int, vulkui_browser_of_apple, (void), {
        return / Macintosh | iPhone | iPad | iPod /.test(navigator.userAgent) ?
                       1 :
                       0;
});
#endif

static bool is_apple(void)
{
#if defined(__APPLE__) /* macOS and iOS */
        return true;
#elif defined(__EMSCRIPTEN__)
        static int known; /* 1: no; 2: yes */

        if (!known)
                known = 1 + vulkui_browser_of_apple();
        return known == 2;
#else
        return false;
#endif
}

static bool wants_glass(VulkUILook look)
{
        return look == VULKUI_LOOK_GLASS ||
               (look == VULKUI_LOOK_SYSTEM && is_apple());
}

/* The roles of Material 3 with the colors of Apple, for what is drawn with
 * vulkui_theme(). They are opaque, as the ones that a program expects there. */
static VulkUITheme colors_of_glass(const GlassTheme *g)
{
        VulkUITheme t = vulkui_baseline_theme(g->dark);
        VulkUIColor low = vulkui_blend(g->group, g->label, 0.04f);
        VulkUIColor high = vulkui_blend(g->group, g->label, 0.08f);
        VulkUIColor soft = vulkui_blend(g->group, g->accent, 0.16f);

        t.background = t.surface = t.surface_dim = g->background;
        t.on_background = t.on_surface = g->label;
        t.primary = t.secondary = t.tertiary = g->accent;
        t.on_primary = t.on_secondary = t.on_tertiary = g->on_accent;
        t.primary_container = t.secondary_container = t.tertiary_container =
                soft;
        t.on_primary_container = t.on_secondary_container =
                t.on_tertiary_container = g->label;
        t.error = g->red;
        t.on_error = vulkui_rgb(0xFFFFFF);
        t.error_container = vulkui_blend(g->group, g->red, 0.16f);
        t.on_error_container = g->red;
        t.surface_bright = t.surface_container_lowest =
                t.surface_container_low = t.surface_container = g->group;
        t.surface_container_high = low;
        t.surface_container_highest = t.surface_variant = high;
        t.on_surface_variant = vulkui_mix(g->group, g->label, 0.6f);
        t.outline = vulkui_mix(g->group, g->label, 0.4f);
        t.outline_variant = vulkui_mix(g->group, g->label, 0.18f);
        t.inverse_primary = g->accent;
        t.inverse_surface = high; /* tooltips */
        t.inverse_on_surface = g->label;
        return t;
}

static const M3Skin glass_skin = { .drawer_panel = adaptive_drawer_panel,
                                   .refresh = adaptive_refresh };

void vulkui_adaptive(VulkUI *ui, const VulkUIAdaptive *o)
{
        static const VulkUIAdaptive usual;
        M3State *m = m3_state(ui);
        VulkUITheme t;
        M3Adaptive now = { .ready = true };

        if (!m)
                return;
        o = o ? o : &usual;
        now.glass = wants_glass(o->look);
        now.dark = o->appearance == VULKUI_FOLLOW_SYSTEM ?
                           ui->frame.dark :
                           o->appearance == VULKUI_ALWAYS_DARK;
        now.accent = o->accent;
        if (m->adaptive.ready && m->adaptive.glass == now.glass &&
            m->adaptive.dark == now.dark && m->adaptive.accent == now.accent)
                return; /* making the colors takes some time */
        m->adaptive = now;
        m->skin = now.glass ? &glass_skin : NULL;
        if (now.glass) {
                glass_set_theme(ui, now.dark ? GLASS_DARK : GLASS_LIGHT,
                                now.accent);
                t = colors_of_glass(glass_theme(ui));
        } else {
                t = now.accent ? vulkui_default_theme(now.dark, now.accent) :
                                 vulkui_baseline_theme(now.dark);
        }
        vulkui_set_theme(ui, &t);
}

bool vulkui_is_glass(const VulkUI *ui)
{
        const M3State *m = m3_state(ui);

        return m && m->skin;
}
