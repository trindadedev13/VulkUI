/* SPDX-License-Identifier: GPL-3.0-only */
/* TimePicker.kt and TimePickerDialog.kt */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "m3.h"

#define DIAL 256 /* dp */
#define OUTER 101
#define INNER 69 /* the hours from 12 to 23 */
#define NEAR 74 /* closer to the center than this are the inner ones */
#define TURN (2 * VULKUI_PI)

static const M3TimePicker plain;

enum { READY, MINUTES };

/* ---- the numbers over the clock ---- */

static int shown_hour(const M3Time *t, const M3TimePicker *o)
{
        int h = t->hour % 12;

        return o->hours24 ? t->hour : h ? h : 12;
}

static void draw_colon(VulkUI *ui, VulkUIRect r)
{
        r.y -= vulkui_dp(ui, 4);
        vulkui_label(ui, VULKUI_DISPLAY_LARGE, r, VULKUI_CENTER,
                     vulkui_theme(ui)->on_surface, ":", false);
}

/* AM and PM, one over the other; true when it changed */
static bool draw_period(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Time *time,
                        const M3TimePicker *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float gap = vulkui_dp(ui, 4);
        bool changed = false;
        int i;

        for (i = 0; i < 2; ++i) {
                VulkUIID part = vulkui_sub_id(id, 20 + (uint32_t)i);
                bool on = (time->hour >= 12) == (i == 1);
                bool held = vulkui_is_held(ui, part);
                const char *text = i ? o->pm : o->am;
                M3Surface s = { .container = on ? t->primary_container :
                                                  t->surface_container_lowest,
                                .content = on ? t->on_primary_container :
                                                t->on_surface_variant };
                VulkUIRect at = r;
                float radius;

                at.h = (r.h - gap) / 2;
                at.y += (float)i * (at.h + gap);
                if (vulkui_clicked(ui, part, at) && !on) {
                        time->hour += i ? 12 : -12;
                        changed = true;
                }
                radius = m3_size(ui, part, PART_PRESS,
                                 on || held ? vulkui_dp(ui, 12) : at.h / 2,
                                 VULKUI_SPRING_FAST);
                m3_round_surface(ui, part, at, radius, &s);
                if (!text)
                        text = i ? "PM" : "AM";
                vulkui_label(ui, VULKUI_TITLE_MEDIUM, at, VULKUI_CENTER,
                             s.content, text, on);
        }
        return changed;
}

static bool draw_display(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Time *time,
                         bool *minutes, const M3TimePicker *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float w = vulkui_dp(ui, o->hours24 ? 114 : 96);
        float colon = vulkui_dp(ui, 24), gap = vulkui_dp(ui, 4);
        float period = o->hours24 ? 0 : vulkui_dp(ui, 52) + gap;
        VulkUIRect at = { r.x + (r.w - 2 * w - colon - period) / 2, r.y, w,
                          vulkui_dp(ui, 80) };
        int i;

        for (i = 0; i < 2; ++i) {
                VulkUIID part = vulkui_sub_id(id, 10 + (uint32_t)i);
                bool on = *minutes == (i == 1);
                M3Surface s = { .container = on ? t->primary_container :
                                                  t->surface_container_highest,
                                .content = on ? t->on_primary_container :
                                                t->on_surface };
                char text[4];

                if (vulkui_clicked(ui, part, at))
                        *minutes = i == 1;
                m3_round_surface(ui, part, at, vulkui_dp(ui, 8), &s);
                snprintf(text, sizeof text, "%02d",
                         abs(i ? time->minute : shown_hour(time, o)) % 100);
                vulkui_label(ui, VULKUI_DISPLAY_LARGE, at, VULKUI_CENTER,
                             s.content, text, false);
                at.x += w;
                at.w = colon;
                if (i == 0)
                        draw_colon(ui, at);
                at.x += colon;
                at.w = w;
        }
        if (o->hours24)
                return false;
        at.x += gap - colon;
        at.w = vulkui_dp(ui, 52);
        return draw_period(ui, id, at, time, o);
}

/* ---- the clock ---- */

static void draw_numbers(VulkUI *ui, float x, float y, float scale,
                         bool minutes, bool hours24, float alpha,
                         VulkUIColor color)
{
        float cell = vulkui_dp(ui, 48);
        int i, ring;

        if (alpha <= 0)
                return;
        for (ring = 0; ring < (!minutes && hours24 ? 2 : 1); ++ring)
                for (i = 0; i < 12; ++i) {
                        float angle = (float)i * TURN / 12 - VULKUI_PI / 2;
                        float far = scale * (ring ? INNER : OUTER);
                        VulkUIRect r = { x + far * cosf(angle) - cell / 2,
                                         y + far * sinf(angle) - cell / 2, cell,
                                         cell };
                        int n = minutes ? i * 5 :
                                ring    ? i + 12 :
                                hours24 ? i :
                                i       ? i :
                                          12;
                        char text[12];

                        snprintf(text, sizeof text, "%d", n);
                        vulkui_label(ui, VULKUI_BODY_LARGE, r, VULKUI_CENTER,
                                     vulkui_faded(color, alpha), text, false);
                }
}

/* the angle of the hand: 0 is up, clockwise */
static float angle_of(const M3Time *time, bool minutes)
{
        return minutes ? (float)time->minute * TURN / 60 :
                         (float)(time->hour % 12) * TURN / 12;
}

/* the number under the finger */
static void point(M3Time *time, bool minutes, const M3TimePicker *o,
                  float angle, bool inner, bool exact)
{
        if (minutes) {
                int m = exact ? (int)roundf(angle / TURN * 60) :
                                (int)roundf(angle / TURN * 12) * 5;

                time->minute = m % 60;
        } else {
                int h = (int)roundf(angle / TURN * 12) % 12;
                bool later = o->hours24 ? inner : time->hour >= 12;

                time->hour = h + (later ? 12 : 0);
        }
}

static bool draw_clock(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Time *time,
                       bool *minutes, const M3TimePicker *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID dial = vulkui_sub_id(id, 1);
        float scale = r.w / DIAL, x = r.x + r.w / 2, y = r.y + r.h / 2;
        float knob = scale * 24, tx, ty, angle, far, hx, hy, on, line[4];
        M3Time before = *time;
        VulkUIMemory *m;
        bool dragged, inner = false;
        VulkUIRect hole;

        dragged = vulkui_dragged(ui, dial, r, &tx, &ty);
        m = vulkui_remember(ui, dial);
        if (!m)
                return false;
        if (dragged) {
                float dx = ui->touch.x - x, dy = ui->touch.y - y;
                float slop = vulkui_dp(ui, 8);
                bool moved = m->i[0] ||
                             fabsf(ui->touch.x - ui->press_x) > slop ||
                             fabsf(ui->touch.y - ui->press_y) > slop;

                /* a tap only counts when it ends */
                m->i[0] = moved && !ui->touch.pressed;
                m->i[1] = 1;
                angle = atan2f(dx, -dy);
                angle = angle < 0 ? angle + TURN : angle;
                inner = sqrtf(dx * dx + dy * dy) < scale * NEAR;
                m->f[0] = angle;
                m->i[2] = inner;
                if (m->i[0]) {
                        point(time, *minutes, o, angle, inner, true);
                        vulkui_spring_put(ui, dial, PART_X, angle, 0);
                        m = vulkui_remember(ui, dial);
                }
        } else if (m->i[1]) { /* it was lifted */
                if (!m->i[0])
                        point(time, *minutes, o, m->f[0], m->i[2], false);
                m->i[0] = m->i[1] = 0;
                *minutes = true;
        }

        /* the hand takes the shortest way */
        if (dragged && m && m->i[0]) {
                angle = m->f[0];
        } else {
                float to = angle_of(time, *minutes);
                float from = m ? m->f[1] : to;

                to += TURN * roundf((from - to) / TURN);
                angle = vulkui_spring(ui, dial, PART_X, to, VULKUI_SPRING);
        }
        m = vulkui_remember(ui, dial);
        if (m)
                m->f[1] = angle;
        inner = !*minutes && o->hours24 && time->hour >= 12;
        far = scale * (inner ? INNER : OUTER);
        hx = x + far * sinf(angle);
        hy = y - far * cosf(angle);

        vulkui_draw_circle(ui, x, y, r.w / 2, t->surface_container_highest);
        on = m3_fraction(ui, dial, PART_ON, *minutes, VULKUI_SPRING_FLAT);
        draw_numbers(ui, x, y, scale, false, o->hours24, 1 - on, t->on_surface);
        draw_numbers(ui, x, y, scale, true, false, on, t->on_surface);
        line[0] = x;
        line[1] = y;
        line[2] = x + (far - knob) * sinf(angle);
        line[3] = y - (far - knob) * cosf(angle);
        vulkui_draw_line(ui, line, 2, vulkui_dp_exact(ui, 2), t->primary);
        vulkui_draw_circle(ui, x, y, vulkui_dp(ui, 4), t->primary);
        vulkui_draw_circle(ui, hx, hy, knob, t->primary);
        /* what the hand covers has another color */
        hole.x = hx - knob;
        hole.y = hy - knob;
        hole.w = hole.h = 2 * knob;
        vulkui_push_round_clip(ui, hole, knob);
        draw_numbers(ui, x, y, scale, false, o->hours24, 1 - on, t->on_primary);
        draw_numbers(ui, x, y, scale, true, false, on, t->on_primary);
        vulkui_pop_clip(ui);
        return time->hour != before.hour || time->minute != before.minute;
}

bool m3_time_picker(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Time *time,
                    const M3TimePicker *o)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        bool minutes = m && m->i[MINUTES], changed;
        VulkUIRect dial;
        float size;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, 280), vulkui_dp(ui, 396));
        changed = draw_display(ui, id, r, time, &minutes, o);
        size = vulkui_dp(ui, DIAL);
        dial.x = r.x + (r.w - size) / 2;
        dial.y = r.y + vulkui_dp(ui, 80 + 36);
        dial.w = dial.h = size;
        changed |= draw_clock(ui, id, dial, time, &minutes, o);
        m = vulkui_remember(ui, id);
        if (m)
                m->i[MINUTES] = minutes;
        return changed;
}

/* ---- typing ---- */

/* no more than two digits: a third one takes the place of both */
static void fit_digits(VulkUI *ui, char *text)
{
        size_t at = ui->edit.cursor;
        char *from, *to, last;

        for (from = to = text; *from != '\0'; ++from)
                if (*from >= '0' && *from <= '9')
                        *to++ = *from;
        *to = '\0';
        if (to - text <= 2)
                return;
        last = at > 0 && at <= (size_t)(to - text) ? text[at - 1] : to[-1];
        text[0] = last;
        text[1] = '\0';
}

typedef struct Limits {
        int min, max;
        int alone; /* from this one on, there can't be a second digit */
} Limits;

/* *done: the number is whole, and another one can follow */
static bool draw_number_field(VulkUI *ui, VulkUIID id, VulkUIRect r, int *value,
                              Limits in, const char *label, bool *done)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIMemory *m = vulkui_remember(ui, id);
        bool on = ui->edit.id == id, valid, changed;
        VulkUIEditor editor = { .font = VULKUI_DISPLAY_MEDIUM,
                                .kind = VULKUI_INPUT_CODE,
                                .cursor = t->on_primary_container,
                                .touch = r };
        float radius = vulkui_dp(ui, 8), w;
        VulkUIRect field = r, under = r;
        char text[8] = "";
        int typed;

        *done = false;
        if (!m)
                return false;
        memcpy(text, m->f, sizeof text);
        text[sizeof text - 1] = '\0';
        if (!on) /* as it is when nobody is typing */
                snprintf(text, sizeof text, "%02d", *value % 100);
        typed = atoi(text);
        valid = text[0] == '\0' || (typed >= in.min && typed <= in.max);

        vulkui_draw_rect(ui, r, radius,
                         on ? t->primary_container :
                              t->surface_container_highest);
        if (on)
                vulkui_draw_outline(ui, r, radius, vulkui_border(ui, 2),
                                    valid ? t->primary : t->error);
        editor.color = on ? t->on_primary_container : t->on_surface;
        w = vulkui_text_width(ui, VULKUI_DISPLAY_MEDIUM, text);
        field.x += (r.w - w) / 2;
        field.w = w;
        changed = vulkui_editor(ui, id, field, text, sizeof text, &editor);
        if (changed)
                fit_digits(ui, text);
        m = vulkui_remember(ui, id);
        if (m)
                memcpy(m->f, text, sizeof text);
        under.y += r.h + vulkui_dp(ui, 7);
        under.h = vulkui_line_height(ui, VULKUI_BODY_SMALL);
        vulkui_label(ui, VULKUI_BODY_SMALL, under, VULKUI_LEFT,
                     valid ? t->on_surface_variant : t->error, label, false);
        typed = atoi(text);
        if (!changed || text[0] == '\0' || typed < in.min || typed > in.max)
                return false;
        *done = text[1] != '\0' || typed >= in.alone;
        if (typed == *value)
                return false;
        *value = typed;
        return true;
}

bool m3_time_input(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Time *time,
                   const M3TimePicker *o)
{
        VulkUIID first = vulkui_sub_id(id, 30), second = vulkui_sub_id(id, 31);
        float colon = vulkui_dp(ui, 24), h = vulkui_dp(ui, 72);
        float gap = vulkui_dp(ui, 4), period;
        VulkUIRect at;
        Limits hours, minutes = { 0, 59, 6 };
        int hour;
        bool changed = false, done;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, 280), vulkui_dp(ui, 95));
        period = o->hours24 ? 0 : vulkui_dp(ui, 52) + gap;
        at.w = vulkui_dp(ui, 96);
        at.h = h;
        at.x = r.x + (r.w - 2 * at.w - colon - period) / 2;
        at.y = r.y;
        hour = shown_hour(time, o);
        hours.min = o->hours24 ? 0 : 1;
        hours.max = o->hours24 ? 23 : 12;
        hours.alone = o->hours24 ? 3 : 2;
        if (draw_number_field(ui, first, at, &hour, hours,
                              o->hour ? o->hour : "Hour", &done)) {
                time->hour = o->hours24 ?
                                     hour :
                                     hour % 12 + (time->hour >= 12 ? 12 : 0);
                changed = true;
        }
        if (done)
                vulkui_focus(ui, second);
        at.x += at.w;
        at.w = colon;
        draw_colon(ui, at);
        at.x += colon;
        at.w = vulkui_dp(ui, 96);
        changed |= draw_number_field(ui, second, at, &time->minute, minutes,
                                     o->minute ? o->minute : "Minute", &done);
        if (!o->hours24) {
                at.x += at.w + gap;
                at.w = vulkui_dp(ui, 52);
                changed |= draw_period(ui, id, at, time, o);
        }
        return changed;
}

/* ---- in a dialog ---- */

M3Answer m3_time_dialog(VulkUI *ui, VulkUIID id, M3Time *time,
                        const M3TimePicker *o)
{
        VulkUIID kept = vulkui_sub_id(id, 1), picker = vulkui_sub_id(id, 2);
        VulkUIMemory *m = vulkui_remember(ui, kept);
        const VulkUITheme *t = vulkui_theme(ui);
        float size = vulkui_dp(ui, 40), content, wide, h, x, y;
        M3Answer answer = M3_WAITING;
        VulkUIRect r, at;
        M3IconButton look = { .content = t->on_surface_variant };
        M3Time now;
        bool input;

        o = o ? o : &plain;
        if (!m)
                return M3_DISMISSED;
        if (!vulkui_layer_is_old(ui, id)) {
                m->i[0] = time->hour;
                m->i[1] = time->minute;
                m->i[2] = o->input;
                m = vulkui_remember(ui, picker);
                if (m)
                        m->i[MINUTES] = 0;
                m = vulkui_remember(ui, kept);
        }
        if (!m)
                return M3_DISMISSED;
        now.hour = m->i[0];
        now.minute = m->i[1];
        input = m->i[2] != 0;
        content = vulkui_dp(ui, input ? 111 : 396);
        wide = o->hours24 ? vulkui_dp(ui, 256) :
                            2 * vulkui_dp(ui, 96) + vulkui_dp(ui, 24) +
                                    vulkui_dp(ui, 4) + vulkui_dp(ui, 52);
        /* the title, 20 dp, what is asked, and the buttons */
        h = m3_size(ui, kept, PART_H,
                    vulkui_dp(ui, 16 + 20) + content + vulkui_dp(ui, 48),
                    VULKUI_SPRING_FLAT);
        if (!vulkui_panel_begin(ui, id, VULKUI_DIALOG, 0, 24, wide, h, &r))
                return M3_DISMISSED;
        vulkui_push_clip(ui, r);
        at = r;
        at.h = vulkui_line_height(ui, VULKUI_LABEL_MEDIUM);
        vulkui_label(ui, VULKUI_LABEL_MEDIUM, at, VULKUI_LEFT, t->on_surface,
                     o->title ? o->title :
                     input    ? "Enter time" :
                                "Select time",
                     false);
        at.y += vulkui_dp(ui, 36);
        at.h = content;
        if (input)
                m3_time_input(ui, picker, at, &now, o);
        else
                m3_time_picker(ui, picker, at, &now, o);

        x = r.x + r.w;
        y = r.y + h - vulkui_dp(ui, 24);
        at.x = r.x + vulkui_dp(ui, 4);
        at.y = y - size / 2;
        at.w = at.h = size;
        if (m3_icon_button(ui, vulkui_sub_id(id, 3), at,
                           (input ? VULKUI_ICON_SCHEDULE :
                                    VULKUI_ICON_KEYBOARD) |
                                   VULKUI_ICON_FILLED,
                           &look)) {
                input = !input;
                vulkui_focus(ui, input ? vulkui_sub_id(picker, 30) : 0);
        }
        if (m3_text_button(ui, vulkui_sub_id(id, 4), &x, y,
                           o->confirm ? o->confirm : "OK", t->primary))
                answer = M3_CONFIRMED;
        x -= vulkui_dp(ui, 8);
        if (m3_text_button(ui, vulkui_sub_id(id, 5), &x, y,
                           o->cancel ? o->cancel : "Cancel", t->primary))
                answer = M3_DISMISSED;
        vulkui_pop_clip(ui);
        vulkui_modal_end(ui);
        m = vulkui_remember(ui, kept);
        if (m) {
                m->i[0] = now.hour;
                m->i[1] = now.minute;
                m->i[2] = input;
        }
        if (answer == M3_CONFIRMED)
                *time = now;
        return answer;
}
