/* SPDX-License-Identifier: GPL-3.0-only
 *
 * One program, with the look of each system: Liquid Glass on macOS and iOS, and
 * Material 3 everywhere else. The widgets are the ones called vulkui_ in md3.h, as
 * vulkui_button(), and what draws them changes:
 *
 *      while (vulkui_next_frame(app)) {
 *              vulkui_adaptive(ui, NULL); // before any widget
 *              if (vulkui_button(ui, ID_SAVE, r, "Save", VULKUI_PRIMARY, true))
 *                      save();
 *      }
 *
 * These change: vulkui_button(), vulkui_segmented(), vulkui_option(),
 * vulkui_switch(), vulkui_slider(), vulkui_text_field(), vulkui_card_begin() and
 * vulkui_modal_begin(). vulkui_theme() too, so what a program draws with its colors
 * goes with them. What is called m3_ or glass_ is always of that one.
 *
 * It is a module, vulkui::adaptive, that brings both.
 */
#ifndef VULKUI_ADAPTIVE_H
#define VULKUI_ADAPTIVE_H

#include <vulkui/glass.h>
#include <vulkui/md3.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum VulkUILook {
        VULKUI_LOOK_SYSTEM, /* the one of the system */
        VULKUI_LOOK_MATERIAL,
        VULKUI_LOOK_GLASS
} VulkUILook;

typedef enum VulkUIAppearance {
        VULKUI_FOLLOW_SYSTEM, /* what the system is using, by VulkUIFrame.dark */
        VULKUI_ALWAYS_LIGHT,
        VULKUI_ALWAYS_DARK
} VulkUIAppearance;

/* All of it is optional. */
typedef struct VulkUIAdaptive {
        VulkUILook look; /* another one, to see it in any system */
        VulkUIAppearance appearance;
        uint32_t accent; /* 0xRRGGBB; 0: the usual one of each look */
} VulkUIAdaptive;

/* Chooses the look, its theme and the background. Call it in each frame, before
 * the widgets; the last parameter may be NULL. */
void vulkui_adaptive(VulkUI *, const VulkUIAdaptive *);

/* What it chose, for what a program wants to do in another way. */
bool vulkui_is_glass(const VulkUI *);

#ifdef __cplusplus
}
#endif

#endif
