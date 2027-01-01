/* SPDX-License-Identifier: GPL-3.0-only */
/* Life cycle and frames. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"
#include <vulkui/surface.h>

VulkUI *vulkui_create(const VulkUIConfig *config)
{
        VulkUI *ui = calloc(1, sizeof *ui);

        if (!ui)
                return NULL;
        ui->layer = -1;
        ui->wait = -1;
        ui->key = -1;
        ui->background = vulkui_rgb(0xFFFFFF);
        ui->shadow = ui->scrim = vulkui_rgb(0);
        if (vulkui_text_create(ui, config) &&
            vulkui_set_density(ui, config->density > 0 ? config->density : 1))
                return ui;
        vulkui_destroy(ui);
        return NULL;
}

void vulkui_destroy(VulkUI *ui)
{
        int i;

        if (!ui)
                return;
        vulkui_detach(ui);
        vulkui_text_destroy(ui);
        for (i = 0; i < MODULE_COUNT; ++i)
                if (ui->modules[i] && ui->modules[i]->free)
                        ui->modules[i]->free(ui);
        vulkui_images_free(ui);
        vulkui_layers_free(ui);
        vulkui_list_free(&ui->screen);
        free(ui->memory);
        free(ui->motions);
        free(ui->copied);
        free(ui->edit.news_text);
        free(ui);
}

bool vulkui_set_density(VulkUI *ui, float density)
{
        if (vulkui_is_attached(ui)) {
                strcpy(ui->error, "The density can only change while detached");
                return false;
        }
        if (!(density > 0) || !vulkui_text_reset(ui)) {
                strcpy(ui->error, density > 0 ? "Out of memory" :
                                                "The density must be positive");
                return false;
        }
        ui->density = density;
        return true;
}

void vulkui_show_behind(VulkUI *ui, bool on)
{
        ui->solid = !on;
}

void vulkui_set_background(VulkUI *ui, VulkUIColor color)
{
        ui->background = color;
        ui->has_background = true;
}

bool vulkui_is_over_light(const VulkUI *ui)
{
        return vulkui_is_light(
                vulkui_mix(ui->background, ui->scrim, ui->dimmed));
}

const char *vulkui_error(const VulkUI *ui)
{
        return ui->error;
}

void vulkui_begin(VulkUI *ui, const VulkUIFrame *frame)
{
        const bool moved = ui->frame.width != frame->width ||
                           ui->frame.height != frame->height ||
                           ui->frame.inset_keyboard != frame->inset_keyboard;

        ui->frame = *frame;
        ui->frame.touch = NULL;
        ui->dt = vulkui_clamp((float)(frame->time - ui->last_time), 0, 0.05f);
        ui->last_time = frame->time;
        if (!ui->animating) /* it was waiting, not moving */
                ui->dt = fminf(ui->dt, 0.016f);
        ui->animating = false;
        ui->wait = -1;
        ui->back = frame->back;
        ui->pointer = VULKUI_POINTER_ARROW;
        ui->scrolling = 0;
        ui->layer = -1;
        ui->dimmed = 0;
        vulkui_text_begin(ui);
        vulkui_draw_begin(ui);
        vulkui_input_begin(ui, frame->touch);
        vulkui_edit_begin(ui, moved);
        vulkui_input_mute(ui, ui->blocked_level > LEVEL_SCREEN);
}

void vulkui_end(VulkUI *ui)
{
        int i;

        while (ui->layer >= 0) /* someone forgot it */
                vulkui_layer_end(ui);
        ui->clip_count = 0;
        vulkui_layers_compose(ui);
        vulkui_edit_end(ui);
        vulkui_spring_end(ui);
        vulkui_input_end(ui);
        ui->key = -1; /* nobody wanted it */
        for (i = 0; i < MODULE_COUNT; ++i)
                if (ui->modules[i] && ui->modules[i]->end)
                        ui->modules[i]->end(ui);
}

bool vulkui_back_pressed(VulkUI *ui)
{
        bool back = ui->back;

        ui->back = false;
        if (back) /* something changes, and it is seen in the next frame */
                vulkui_animate(ui);
        return back;
}

bool vulkui_back_is_unused(const VulkUI *ui)
{
        return ui->back;
}

const VulkUIFrame *vulkui_current_frame(const VulkUI *ui)
{
        return &ui->frame;
}

void vulkui_animate(VulkUI *ui)
{
        ui->animating = true;
}

bool vulkui_is_animating(const VulkUI *ui)
{
        return ui->animating;
}

void vulkui_animate_after(VulkUI *ui, float seconds)
{
        seconds = fmaxf(seconds, 0);
        if (ui->wait < 0 || seconds < ui->wait)
                ui->wait = seconds;
}

float vulkui_wait(const VulkUI *ui)
{
        return ui->animating ? 0 : ui->wait;
}

float vulkui_dp(const VulkUI *ui, float dp)
{
        float px = dp * ui->density;

        return fabsf(px) < 1 ? px : floorf(px + 0.5f);
}

float vulkui_dp_exact(const VulkUI *ui, float dp)
{
        return dp * ui->density;
}

float vulkui_border(const VulkUI *ui, float dp)
{
        return ceilf(dp * ui->density - 0.01f);
}

VulkUIID vulkui_sub_id(VulkUIID id, uint32_t part)
{
        /* FNV-1a; far from the small numbers that programs use */
        uint32_t h = 2166136261u, words[2], i, k;

        words[0] = id;
        words[1] = part;
        for (i = 0; i < 2; ++i)
                for (k = 0; k < 32; k += 8)
                        h = (h ^ (words[i] >> k & 255)) * 16777619u;
        return h | 0x80000000u;
}

float vulkui_clamp(float v, float min, float max)
{
        return v < min ? min : v > max ? max : v;
}

float vulkui_lerp(float a, float b, float t)
{
        return a + (b - a) * t;
}

bool vulkui_reserve(void **items, size_t *cap, size_t count, size_t size)
{
        size_t more = *cap ? *cap : 64;
        void *p;

        if (count <= *cap)
                return true;
        while (more < count)
                more *= 2;
        p = realloc(*items, more * size);
        if (!p)
                return false;
        *items = p;
        *cap = more;
        return true;
}

bool vulkui_grow(void **items, size_t *cap, size_t count, size_t size)
{
        return vulkui_reserve(items, cap, count + 1, size);
}
