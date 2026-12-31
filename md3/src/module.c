/* SPDX-License-Identifier: GPL-3.0-only */
/* What joins Material 3 to the core, that knows nothing of it: the state that
 * it keeps in a VulkUI, and the theme, which is part of that. */
#include <stdlib.h>

#include "m3.h"

static void pressed(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        m3_ripple_start(ui, id, r);
}

static void end(VulkUI *ui)
{
        m3_ripples_end(ui);
}

static void release(VulkUI *ui)
{
        M3State *m = ui->module_data[MODULE_MD3];

        m3_shapes_free(m->shapes);
        free(m);
        ui->module_data[MODULE_MD3] = NULL;
        ui->modules[MODULE_MD3] = NULL;
}

static const VulkUIModule module = { pressed, end, release };

/* what the core draws by itself */
static void use_colors(VulkUI *ui, const VulkUITheme *t)
{
        ui->shadow = t->shadow;
        ui->scrim = t->scrim;
        ui->calm = t->calm;
}

M3State *m3_state(const VulkUI *known)
{
        /* Asking for the theme does not change what is seen of it, but the first
         * time has to make it. */
        VulkUI *ui = (VulkUI *)known;
        M3State *m = ui->module_data[MODULE_MD3];

        if (m)
                return m;
        m = calloc(1, sizeof *m);
        if (!m)
                return NULL;
        m->theme = vulkui_baseline_theme(false);
        ui->module_data[MODULE_MD3] = m;
        ui->modules[MODULE_MD3] = &module;
        use_colors(ui, &m->theme);
        if (!ui->has_background)
                ui->background = m->theme.background;
        return m;
}

const M3Widgets *m3_widgets(const VulkUI *ui)
{
        const M3State *m = m3_state(ui);

        return m ? m->widgets : NULL;
}

void vulkui_set_theme(VulkUI *ui, const VulkUITheme *t)
{
        M3State *m = m3_state(ui);

        if (!m)
                return;
        m->theme = *t;
        use_colors(ui, t);
        vulkui_set_background(ui, t->background);
}

const VulkUITheme *vulkui_theme(const VulkUI *ui)
{
        static const VulkUITheme none; /* without memory */
        const M3State *m = m3_state(ui);

        return m ? &m->theme : &none;
}
