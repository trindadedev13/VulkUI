/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared by the files of this module only. */
#ifndef VULKUI_ADAPTIVE_INTERNAL_H
#define VULKUI_ADAPTIVE_INTERNAL_H

#include <vulkui/adaptive.h>

#include "lg.h"
#include "m3.h"

/* widgets.c: the ones of md3.h, made of glass */
extern const M3Widgets vulkui_glass_widgets;
/* the one of vulkui_button(), with an icon or a label */
bool adaptive_button(VulkUI *, VulkUIID, VulkUIRect, VulkUIIcon,
                     const char *label, VulkUIButtonKind, bool enabled);

/* page.c and lists.c: parts of M3Widgets */
void adaptive_drawer_panel(VulkUI *, VulkUIRect);
void adaptive_refresh(VulkUI *, VulkUIRect, float part);

/* buttons.c: the same items for each module; return how many */
#define ADAPTIVE_ITEMS 64
int adaptive_m3_items(M3Item *, const VulkUIItem *, int n);
int adaptive_glass_items(GlassItem *, const VulkUIItem *, int n);

#endif
