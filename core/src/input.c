/* SPDX-License-Identifier: GPL-3.0-only */
/* Turns the touch into clicks, drags and scrolling. */
#include <math.h>
#include <string.h>

#include "internal.h"

#define SLOP 10 /* dp that a finger moves without meaning it */
#define LONG_PRESS 0.5f /* seconds */
/* In a list, a widget only looks pressed after this time: what comes next may
 * be a finger that scrolls. */
#define TAP_DELAY 0.1f
#define SPEED_TIME 0.1 /* seconds; the speed is the one of the last ones */
#define CLICKS_TIME 0.4 /* seconds between the ones that count together */

/* never inside of anything */
static const VulkUITouch no_touch = { .x = -1e9f, .y = -1e9f };

/* ---- how fast the finger goes ---- */

static void sample(VulkUI *ui)
{
        if (ui->sample_count == MAX_SAMPLES) {
                memmove(ui->samples, ui->samples + 1,
                        (MAX_SAMPLES - 1) * sizeof *ui->samples);
                --ui->sample_count;
        }
        ui->samples[ui->sample_count].x = ui->real.x;
        ui->samples[ui->sample_count].y = ui->real.y;
        ui->samples[ui->sample_count++].time = ui->frame.time;
}

/* the line that is closest to the last positions */
void vulkui_finger_speed(const VulkUI *ui, float *x, float *y)
{
        double now = ui->frame.time, n = 0, st = 0, sx = 0, sy = 0;
        double stt = 0, stx = 0, sty = 0, den;
        int i;

        *x = *y = 0;
        for (i = 0; i < ui->sample_count; ++i) {
                double t = ui->samples[i].time - now;
                double px = ui->samples[i].x - ui->real.x;
                double py = ui->samples[i].y - ui->real.y;

                if (t < -SPEED_TIME)
                        continue;
                ++n;
                st += t;
                sx += px;
                sy += py;
                stt += t * t;
                stx += t * px;
                sty += t * py;
        }
        den = n * stt - st * st;
        if (n < 2 || den < 1e-9)
                return;
        *x = (float)((n * stx - st * sx) / den);
        *y = (float)((n * sty - st * sy) / den);
}

/* ---- frames ---- */

bool vulkui_is_inside(VulkUIRect r, float x, float y)
{
        return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

static void count_click(VulkUI *ui)
{
        float x = fabsf(ui->real.x - ui->press_x);
        float y = fabsf(ui->real.y - ui->press_y);

        if (ui->clicks > 0 && x + y < vulkui_dp(ui, SLOP) &&
            ui->frame.time - ui->press_time < CLICKS_TIME)
                ++ui->clicks;
        else
                ui->clicks = 1;
}

void vulkui_input_begin(VulkUI *ui, const VulkUITouch *t)
{
        /* nothing new: the finger, or the mouse, is where it was */
        ui->real = t ? *t : ui->touch;
        if (!t) {
                ui->real.pressed = ui->real.released = false;
                ui->real.scroll = ui->real.scroll_x = ui->real.zoom = 0;
                ui->real.right = false;
        }
        if (ui->real.cancelled) {
                ui->held = 0;
                ui->real = no_touch;
        }
        if (ui->real.pressed) {
                ui->held = 0;
                ui->held_level = -1;
                ui->held_is_slider = ui->panning = false;
                ui->in_list = ui->waiting = false;
                ui->held_time = 0;
                count_click(ui);
                ui->press_time = ui->frame.time;
                ui->under = 0;
                ui->press_x = ui->last_x = ui->real.x;
                ui->press_y = ui->last_y = ui->real.y;
                ui->sample_count = 0;
        } else if (ui->real.down) {
                ui->held_time = (float)(ui->frame.time - ui->press_time);
        }
        if (ui->real.down || ui->real.released)
                sample(ui);
        ui->touch = ui->real;
        /* what started somewhere goes on being of who has it */
        if (ui->real.pressed || !(ui->real.down || ui->real.released))
                ui->covered = vulkui_layers_cover(ui, ui->real.x, ui->real.y);

        ui->hovered = ui->hover_next;
        ui->hover_next = 0;
        ui->hover_level = -1;
        memcpy(ui->wheel, ui->wheel_next, sizeof ui->wheel);
        memset(ui->wheel_next, 0, sizeof ui->wheel_next);
        /* wakes up for the long presses */
        if (ui->real.down && ui->held && ui->held_time < LONG_PRESS)
                vulkui_animate_after(ui, LONG_PRESS - ui->held_time);
}

static void look_pressed(VulkUI *ui)
{
        int i;

        ui->waiting = false;
        for (i = 0; i < MODULE_COUNT; ++i)
                if (ui->modules[i] && ui->modules[i]->pressed)
                        ui->modules[i]->pressed(ui, ui->pressed,
                                                ui->pressed_rect);
}

void vulkui_input_end(VulkUI *ui)
{
        if (ui->pressed == 0 || ui->pressed != ui->held) {
                ui->waiting = false;
        } else if (ui->real.pressed) {
                ui->waiting = ui->in_list;
                if (ui->waiting)
                        vulkui_animate_after(ui, TAP_DELAY);
                else
                        look_pressed(ui);
        } else if (ui->waiting) {
                if (ui->held_time >= TAP_DELAY || ui->real.released)
                        look_pressed(ui);
                else
                        vulkui_animate_after(ui, TAP_DELAY - ui->held_time);
        }
        if (ui->real.released) {
                ui->held = 0;
                ui->long_pressed = 0;
        }
        if (ui->real.down) {
                ui->last_x = ui->real.x;
                ui->last_y = ui->real.y;
        }
        ui->touch = ui->real.down || ui->real.hover ? ui->real : no_touch;
        ui->touch.zoom = 0;
        ui->touch.right = false;
        /* another frame shows what is under the mouse */
        if (ui->hover_next != ui->hovered)
                vulkui_animate(ui);
}

static int level(const VulkUI *ui)
{
        return ui->layer >= 0 ? ui->layers[ui->layer]->level : LEVEL_SCREEN;
}

void vulkui_input_mute(VulkUI *ui, bool muted)
{
        ui->muted = muted;
        ui->touch = muted || (ui->covered && level(ui) < LEVEL_POPUP) ?
                            no_touch :
                            ui->real;
}

/* ---- where ---- */

bool vulkui_touches(const VulkUI *ui, VulkUIRect r)
{
        return vulkui_is_inside(r, ui->touch.x, ui->touch.y) &&
               vulkui_is_inside(vulkui_clip(ui), ui->touch.x, ui->touch.y);
}

const VulkUITouch *vulkui_touch(const VulkUI *ui)
{
        return &ui->touch;
}

int vulkui_clicks(const VulkUI *ui)
{
        return ui->clicks;
}

bool vulkui_right_clicked(VulkUI *ui, VulkUIRect r)
{
        if (!ui->touch.right || !vulkui_touches(ui, r))
                return false;
        ui->touch.right = false; /* what is behind does not get it */
        return true;
}

float vulkui_zoomed(VulkUI *ui, VulkUIRect r)
{
        float zoom = ui->touch.zoom;

        return zoom > 0 && vulkui_touches(ui, r) ? zoom : 1;
}

void vulkui_set_pointer(VulkUI *ui, VulkUIPointer p)
{
        ui->pointer = p;
}

VulkUIPointer vulkui_pointer(const VulkUI *ui)
{
        return ui->pointer;
}

/* The last widget drawn wins, because it is the one on top; but not over what
 * is in a higher layer. */
static bool take(VulkUI *ui, VulkUIID id, bool is_slider)
{
        if (level(ui) < ui->held_level)
                return false;
        if (level(ui) > ui->held_level)
                ui->in_list = ui->panning = false;
        else if (ui->panning) /* the tap only stopped a list */
                return false;
        ui->held = id;
        ui->held_level = level(ui);
        ui->held_is_slider = is_slider;
        ui->pressed = 0;
        return true;
}

static void hover(VulkUI *ui, VulkUIID id)
{
        if (level(ui) >= ui->hover_level) {
                ui->hover_next = id;
                ui->hover_level = level(ui);
        }
}

/* ---- clicks and drags ---- */

bool vulkui_clicked(VulkUI *ui, VulkUIID id, VulkUIRect r)
{
        bool in = vulkui_touches(ui, r);

        if (ui->touch.hover && in)
                hover(ui, id);
        if (ui->touch.pressed && in && take(ui, id, false)) {
                ui->pressed = id;
                ui->pressed_rect = r;
        }
        return ui->touch.released && id != 0 && ui->held == id &&
               ui->long_pressed != id && in;
}

bool vulkui_dragged(VulkUI *ui, VulkUIID id, VulkUIRect r, float *tx, float *ty)
{
        bool in = vulkui_touches(ui, r);

        if (ui->touch.hover && in)
                hover(ui, id);
        if (ui->touch.pressed && in)
                take(ui, id, true);
        if (ui->held != id || !(ui->touch.down || ui->touch.released))
                return false;
        *tx = vulkui_clamp((ui->touch.x - r.x) / r.w, 0, 1);
        *ty = vulkui_clamp((ui->touch.y - r.y) / r.h, 0, 1);
        return true;
}

bool vulkui_is_held(const VulkUI *ui, VulkUIID id)
{
        return id != 0 && ui->held == id && !ui->waiting;
}

bool vulkui_is_hovered(const VulkUI *ui, VulkUIID id)
{
        return id != 0 && ui->hovered == id;
}

bool vulkui_long_pressed(VulkUI *ui, VulkUIID id)
{
        if (id == 0 || ui->held != id || !ui->touch.down ||
            ui->long_pressed == id || ui->held_time < LONG_PRESS)
                return false;
        ui->long_pressed = id;
        return true;
}

/* ---- sliding ---- */

/* A finger that moves away in one direction is not on a button anymore: it is
 * taking what is under it somewhere. After a long press it stays there: it may
 * be selecting something. */
static bool steal(VulkUI *ui, VulkUIID id, VulkUIRect area, VulkUIAxis axis)
{
        float dx = fabsf(ui->touch.x - ui->press_x);
        float dy = fabsf(ui->touch.y - ui->press_y);
        float along = axis == VULKUI_VERTICAL ? dy : dx;
        float across = axis == VULKUI_VERTICAL ? dx : dy;

        if (ui->panning || ui->held_is_slider || ui->held_level > level(ui) ||
            (ui->held != 0 && ui->held == ui->long_pressed) ||
            along <= vulkui_dp(ui, SLOP) || along < across ||
            !vulkui_is_inside(area, ui->press_x, ui->press_y) ||
            !vulkui_is_inside(vulkui_clip(ui), ui->press_x, ui->press_y))
                return false;
        ui->held = id;
        ui->panning = true;
        return true;
}

bool vulkui_panned(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIAxis axis,
                   float *delta, float *speed)
{
        const VulkUITouch *t = &ui->touch;
        bool vertical = axis == VULKUI_VERTICAL;

        *delta = *speed = 0;
        /* so that there is something held; buttons over it may take it */
        if (t->pressed && vulkui_touches(ui, r) && ui->held == 0)
                take(ui, id, false);
        if (t->down && !t->pressed)
                steal(ui, id, r, axis);
        if (ui->held != id || !ui->panning)
                return false;
        if (t->released) {
                float x, y;

                vulkui_finger_speed(ui, &x, &y);
                *speed = vertical ? y : x;
                if (*speed == 0)
                        *speed = 1e-6f; /* it was lifted anyway */
                return false;
        }
        *delta = vertical ? t->y - ui->last_y : t->x - ui->last_x;
        return true;
}

/* ---- scrolling ---- */

/* the edges of Android 12 and later: EdgeEffect */
#define EDGE_STIFFNESS 608
#define EDGE_DAMPING 0.98f
#define EDGE_ABSORB 13 /* how much of the speed of a fling goes there */

/* The fling of Android: SplineBasedDecay of Compose, OverScroller of the
 * system. The faster it starts, the longer and the farther it goes. */
#define FLING_FRICTION 0.015f
#define FLING_INFLEXION 0.35f
#define FLING_TENSION 0.5f
#define FLING_RATE 2.358201815f /* ln 0.78 / ln 0.9 */
/* gravity, in pixels per second squared, at 160 dpi, with a friction */
#define FLING_COEFFICIENT (9.80665f * 39.37f * 160 * 0.84f)

static float fling_strength(const VulkUI *ui, float speed)
{
        return logf(FLING_INFLEXION * fabsf(speed) /
                    (FLING_FRICTION * FLING_COEFFICIENT * ui->density));
}

static float fling_duration(const VulkUI *ui, float speed)
{
        return expf(fling_strength(ui, speed) / (FLING_RATE - 1));
}

static float fling_distance(const VulkUI *ui, float speed)
{
        float d =
                FLING_FRICTION * FLING_COEFFICIENT * ui->density *
                expf(FLING_RATE / (FLING_RATE - 1) * fling_strength(ui, speed));

        return speed < 0 ? -d : d;
}

/* how much of the way is done after a part of the time */
static float fling_progress(float t)
{
        const float p1 = FLING_TENSION * FLING_INFLEXION, p2 = FLING_INFLEXION;
        float low = 0, high = 1, x = t, k;
        int i;

        if (t >= 1)
                return 1;
        for (i = 0; i < 20; ++i) {
                x = (low + high) / 2;
                k = 3 * x * (1 - x);
                if (k * ((1 - x) * p1 + x * p2) + x * x * x < t)
                        low = x;
                else
                        high = x;
        }
        k = 3 * x * (1 - x);
        return k * ((1 - x) * FLING_TENSION + x) + x * x * x;
}

static void fling(VulkUI *ui, VulkUIMemory *m, float limit)
{
        float duration = fling_duration(ui, m->fling), old = m->offset;

        m->fling_time += ui->dt;
        m->offset = m->fling_from +
                    fling_distance(ui, m->fling) *
                            fling_progress(m->fling_time / duration);
        m->velocity = ui->dt > 0 ? (m->offset - old) / ui->dt : 0;
        if (m->offset < 0 || m->offset > limit)
                m->over_speed = m->velocity * EDGE_ABSORB / fmaxf(m->size, 1);
        if (m->fling_time >= duration || m->offset <= 0 || m->offset >= limit)
                m->fling = m->velocity = 0;
        else
                vulkui_animate(ui);
}

void vulkui_edge_drag(VulkUI *ui, VulkUIMemory *m, float d, float limit)
{
        float size = fmaxf(m->size, 1), over = m->over + d / size, to;

        if (limit <= 0 || ui->still) {
                m->offset += d;
                return;
        }
        if (m->over != 0) { /* first it goes back */
                bool still_over = (over > 0) == (m->over > 0);

                m->over = still_over ? over : 0;
                if (still_over)
                        return;
                d = over * size;
        }
        to = m->offset + d;
        m->over = to < 0 ? to / size : to > limit ? (to - limit) / size : 0;
        m->offset = to;
}

void vulkui_edge_release(VulkUI *ui, VulkUIMemory *m)
{
        float before = m->over;

        vulkui_spring_step(&m->over, &m->over_speed, EDGE_DAMPING,
                           EDGE_STIFFNESS, ui->dt);
        /* it does not go to the other side */
        if ((before != 0 && before * m->over < 0) || ui->still ||
            fabsf(m->over) + fabsf(m->over_speed) / 25 < 0.0005f)
                m->over = m->over_speed = 0;
        else
                vulkui_animate(ui);
}

void vulkui_input_scroll(VulkUI *ui, VulkUIMemory *m, VulkUIRect area,
                         VulkUIAxis axis, float limit)
{
        const VulkUITouch *t = &ui->touch;
        bool vertical = axis == VULKUI_VERTICAL;
        bool in = vulkui_is_inside(area, t->x, t->y) &&
                  vulkui_is_inside(vulkui_clip(ui), t->x, t->y);
        float wheel = vertical ? t->scroll : t->scroll_x;

        m->limit = limit;
        if (in && limit > 0) {
                ui->wheel_next[axis] = m->id;
                if (wheel != 0 &&
                    (ui->wheel[axis] == 0 || ui->wheel[axis] == m->id)) {
                        m->offset += wheel;
                        m->velocity = m->fling = 0;
                }
        }
        if (t->pressed && in) {
                bool moving = m->fling != 0;

                m->velocity = m->fling = m->over_speed = 0;
                if (vertical && limit > 0)
                        ui->under = m->id;
                if (level(ui) >= ui->held_level && (vertical || limit > 0)) {
                        take(ui, m->id, false);
                        ui->in_list = true;
                        ui->panning = moving; /* it only stops the list */
                }
        } else if (t->down) {
                if (limit > 0 || vertical)
                        steal(ui, m->id, area, axis);
                if (ui->held == m->id) {
                        float d = vertical ? ui->last_y - t->y :
                                             ui->last_x - t->x;

                        vulkui_edge_drag(ui, m, d, limit);
                        m->velocity = ui->dt > 0 ? d / ui->dt : 0;
                }
        } else if (t->released && ui->held == m->id) {
                float x, y;

                vulkui_finger_speed(ui, &x, &y);
                m->fling = vertical ? -y : -x;
                m->fling_time = 0;
                m->fling_from = m->offset;
                if (fabsf(m->fling) < vulkui_dp(ui, 50) || ui->still ||
                    m->over != 0)
                        m->fling = 0;
                else
                        vulkui_animate(ui);
                m->velocity = 0;
        }
        if (m->fling != 0 && !(t->released && ui->held == m->id))
                fling(ui, m, limit);
        if ((m->over != 0 || m->over_speed != 0) &&
            !(t->down && ui->held == m->id))
                vulkui_edge_release(ui, m);
        m->offset = vulkui_clamp(m->offset, 0, limit);
}
