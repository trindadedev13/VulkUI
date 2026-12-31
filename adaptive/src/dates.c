/* SPDX-License-Identifier: GPL-3.0-only */
/* The calendar and the wheels of Apple, and the dialogs with them. */
#include <math.h>
#include <stdio.h>

#include "adaptive.h"

#define WIDEST 360 /* dp */
#define HEADER 44
#define WEEK 28
#define DAY 44
#define WHEEL_ROW 36
#define WHEEL_ROWS 5
#define BUTTONS 48

static const char *const month_names[] = { "January", "February", "March",
                                           "April",   "May",      "June",
                                           "July",    "August",   "September",
                                           "October", "November", "December" };

static int days_in(int year, int month)
{
        static const int days[] = { 31, 28, 31, 30, 31, 30,
                                    31, 31, 30, 31, 30, 31 };
        bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;

        return days[month - 1] + (month == 2 && leap);
}

/* of the first day; 0 is Sunday */
static int first_weekday(int year, int month)
{
        static const int shift[] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };

        year -= month < 3;
        return (year + year / 4 - year / 100 + year / 400 + shift[month - 1] +
                1) %
               7;
}

/* to compare them; 0 is none */
static int number(VulkUIDate d)
{
        return d.year * 10000 + (d.year ? d.month * 100 + d.day : 0);
}

/* The month that is shown is remembered: years * 12 + month from 0 on. */
static int shown_month(VulkUI *ui, VulkUIID id, VulkUIDate d,
                       const VulkUIDatePicker *o)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        int month;

        if (!d.year)
                d = o->today;
        month = d.year ? d.year * 12 + d.month - 1 : 2000 * 12;
        if (!m)
                return month;
        /* i[1]: the date that it was made for. Another one takes it there */
        if (!m->i[0] || (d.year && m->i[1] != month)) {
                m->i[0] = month + 1;
                m->i[1] = month;
        }
        return m->i[0] - 1;
}

/* Two rounds, for a range, or one: then start and end are the same. Returns the
 * day that was tapped, or 0. */
static int calendar(VulkUI *ui, VulkUIID id, VulkUIRect r, int month, int start,
                    int end, const VulkUIDatePicker *o)
{
        static const char *const letters[] = {
                "S", "M", "T", "W", "T", "F", "S"
        };
        const GlassTheme *t = glass_theme(ui);
        int year = month / 12, m = month % 12 + 1, n = days_in(year, m), day;
        int before = (first_weekday(year, m) - o->first_weekday + 7) % 7;
        int today = number(o->today), min = number(o->min);
        int max = number(o->max), hit = 0;
        VulkUIRect line = { r.x, r.y, r.w, vulkui_dp(ui, WEEK) };
        float h = vulkui_dp(ui, DAY), round = vulkui_dp(ui, 40);

        for (day = 0; day < 7; ++day) {
                int which = (day + o->first_weekday) % 7;

                vulkui_label(ui, VULKUI_GLASS_FOOTNOTE,
                             vulkui_split(line, day, 7, 0), VULKUI_CENTER,
                             t->tertiary,
                             o->weekdays ? o->weekdays[which] : letters[which],
                             true);
        }
        for (day = 1; day <= n; ++day) {
                int cell = before + day - 1;
                int now = number((VulkUIDate){ year, m, day });
                VulkUIID one = vulkui_sub_id(id, (uint32_t)day + 100);
                bool off = (min && now < min) || (max && now > max);
                bool on = now == start || now == end;
                bool inside = end && now > start && now < end;
                VulkUIColor color = off          ? t->tertiary :
                                    on           ? t->on_accent :
                                    now == today ? t->accent :
                                                   t->label;
                VulkUIRect at;
                char text[16];

                line = (VulkUIRect){ r.x,
                                     r.y + vulkui_dp(ui, WEEK) +
                                             h * (float)(cell / 7),
                                     r.w, h };
                at = vulkui_split(line, cell % 7, 7, 0);
                if (inside)
                        vulkui_draw_rect(ui, vulkui_middle(at, at.w, round), 0,
                                         vulkui_with_alpha(t->accent, 0.16f));
                if (on)
                        vulkui_draw_circle(ui, at.x + at.w / 2, at.y + h / 2,
                                           round / 2, t->accent);
                else if (vulkui_is_held(ui, one) && !off)
                        vulkui_draw_circle(ui, at.x + at.w / 2, at.y + h / 2,
                                           round / 2, t->fill);
                snprintf(text, sizeof text, "%d", day);
                vulkui_label(ui, VULKUI_GLASS_BODY, at, VULKUI_CENTER, color,
                             text, on || now == today);
                if (vulkui_clicked(ui, one, at) && !off)
                        hit = day;
        }
        return hit;
}

/* The header with its arrows, and the calendar. False if no day was tapped. */
static bool glass_date(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIDate start,
                       VulkUIDate end, const VulkUIDatePicker *o,
                       VulkUIDate *tapped)
{
        const GlassTheme *t = glass_theme(ui);
        int month = shown_month(ui, id, start, o), move = 0, day;
        float w = fminf(r.w, vulkui_dp(ui, WIDEST)), side;
        VulkUIRect head, at;
        VulkUIMemory *m;
        char text[96];

        r.x += (r.w - w) / 2;
        r.w = w;
        side = vulkui_dp(ui, HEADER);
        head = (VulkUIRect){ r.x + vulkui_dp(ui, 12), r.y,
                             w - 2 * side - vulkui_dp(ui, 12), side };
        snprintf(text, sizeof text, "%s %d",
                 (o->months ? o->months : month_names)[month % 12], month / 12);
        vulkui_label(ui, VULKUI_GLASS_BODY, head, VULKUI_LEFT, t->label, text,
                     true);
        at = (VulkUIRect){ r.x + w - 2 * side, r.y, side, side };
        if (vulkui_clicked(ui, vulkui_sub_id(id, 1), at))
                move = -1;
        vulkui_icon_at(ui, VULKUI_ICON_CHEVRON_LEFT, at.x + side / 2,
                       at.y + side / 2, vulkui_dp(ui, 28), 0, t->accent);
        at.x += side;
        if (vulkui_clicked(ui, vulkui_sub_id(id, 2), at))
                move = 1;
        vulkui_icon_at(ui, VULKUI_ICON_CHEVRON_RIGHT, at.x + side / 2,
                       at.y + side / 2, vulkui_dp(ui, 28), 0, t->accent);
        r.y += side;
        r.h -= side;
        day = calendar(ui, id, r, month, number(start), number(end), o);
        m = vulkui_remember(ui, id);
        month += move;
        if (move && m && month >= 1900 * 12 && month < 2101 * 12) {
                m->i[0] = month + 1;
                vulkui_animate(ui);
        }
        if (!day)
                return false;
        *tapped = (VulkUIDate){ month / 12, month % 12 + 1, day };
        return true;
}

static bool same(VulkUIDate a, VulkUIDate b)
{
        return number(a) == number(b);
}

float vulkui_date_picker_height(const VulkUI *ui)
{
        if (!vulkui_is_glass(ui))
                return vulkui_dp(ui, 512);
        return vulkui_dp(ui, HEADER) + vulkui_dp(ui, WEEK) +
               6 * vulkui_dp(ui, DAY);
}

bool vulkui_date_picker(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUIDate *date,
                        const VulkUIDatePicker *o)
{
        static const VulkUIDatePicker plain;
        VulkUIDate now;

        o = o ? o : &plain;
        if (!vulkui_is_glass(ui))
                return m3_date_picker(
                        ui, id,
                        vulkui_middle(r, fminf(r.w, vulkui_dp(ui, WIDEST)),
                                      r.h),
                        date, o);
        if (!glass_date(ui, id, r, *date, *date, o, &now) || same(now, *date))
                return false;
        *date = now;
        return true;
}

bool vulkui_date_range_picker(VulkUI *ui, VulkUIID id, VulkUIRect r,
                              VulkUIDate *start, VulkUIDate *end,
                              const VulkUIDatePicker *o)
{
        static const VulkUIDatePicker plain;
        VulkUIDate now;
        VulkUIMemory *m;
        int month;

        o = o ? o : &plain;
        if (!vulkui_is_glass(ui))
                return m3_date_range_picker(ui, id, r, start, end, o);
        if (!glass_date(ui, id, r, *start, *end, o, &now))
                return false;
        if (start->year && !end->year && number(now) >= number(*start)) {
                *end = now;
                return true;
        }
        *start = now;
        *end = (VulkUIDate){ 0 };
        m = vulkui_remember(ui, id); /* stays in the month that is seen */
        month = now.year * 12 + now.month - 1;
        if (m) {
                m->i[0] = month + 1;
                m->i[1] = month;
        }
        return true;
}

/* ---- wheels ---- */

typedef struct Wheel {
        int n; /* the value goes from 0 to n - 1 */
        bool turns; /* after the last one comes the first */
        bool two; /* always with two digits */
        const char *const *texts; /* instead of numbers */
} Wheel;

static int wrap(int i, int n)
{
        return ((i % n) + n) % n;
}

/* A finger moves it, and it stops at the closest one. The place where it is,
 * counted from the first one and without going back to it, is in the memory. */
static bool wheel(VulkUI *ui, VulkUIID id, VulkUIRect r, const Wheel *w,
                  int *value)
{
        const GlassTheme *t = glass_theme(ui);
        VulkUIMemory *m = vulkui_remember(ui, id);
        float h = vulkui_dp(ui, WHEEL_ROW), x, y, at, middle = r.y + r.h / 2;
        int old = *value, i, to;

        if (!m)
                return false;
        /* i[0]: it is known. i[1]: where it stops. f[0]: where it was taken */
        if (!m->i[0] || wrap(m->i[1], w->n) != *value) {
                m->i[0] = 1;
                m->i[1] = *value;
                vulkui_spring_put(ui, id, PART_DRAG, (float)*value, 0);
        }
        at = vulkui_spring(ui, id, PART_DRAG, (float)m->i[1], VULKUI_SPRING);
        if (vulkui_dragged(ui, id, r, &x, &y)) {
                float moved = (ui->touch.y - ui->press_y) / h;

                m = vulkui_remember(ui, id);
                if (ui->touch.pressed)
                        m->f[0] = at;
                at = m->f[0] - moved;
                if (ui->touch.released) {
                        float sx, sy;

                        if (fabsf(moved) < 0.15f) { /* a tap in another one */
                                at = m->f[0] + (ui->touch.y - middle) / h;
                        } else { /* it goes on for a while */
                                vulkui_finger_speed(ui, &sx, &sy);
                                vulkui_spring_put(ui, id, PART_DRAG, at,
                                                  -sy / h);
                                at -= sy / h * 0.2f;
                        }
                        to = (int)floorf(at + 0.5f);
                        if (!w->turns)
                                to = (int)vulkui_clamp((float)to, 0,
                                                       (float)w->n - 1);
                        m->i[1] = to;
                        *value = wrap(to, w->n);
                        at = vulkui_spring(ui, id, PART_DRAG, (float)to,
                                           VULKUI_SPRING);
                } else {
                        if (!w->turns)
                                at = vulkui_clamp(at, -0.4f,
                                                  (float)w->n - 0.6f);
                        vulkui_spring_put(ui, id, PART_DRAG, at, 0);
                        /* the value goes with it, and so does what the memory
                         * says, to not be taken as a change of the program */
                        to = (int)vulkui_clamp(
                                floorf(at + 0.5f), w->turns ? -1e6f : 0,
                                w->turns ? 1e6f : (float)w->n - 1);
                        m->i[1] = to;
                        *value = wrap(to, w->n);
                }
        }
        vulkui_push_clip(ui, r);
        for (i = (int)floorf(at) - 2; i <= (int)floorf(at) + 3; ++i) {
                float far = (float)i - at, k = fabsf(far);
                VulkUIRect one = { r.x, middle - h / 2 + far * h, r.w, h };
                char text[8];

                if (!w->turns && (i < 0 || i >= w->n))
                        continue;
                snprintf(text, sizeof text, w->two ? "%02d" : "%d",
                         wrap(i, w->n));
                vulkui_label(ui, VULKUI_GLASS_TITLE_3, one, VULKUI_CENTER,
                             vulkui_faded(t->label,
                                          vulkui_clamp(1 - k * 0.38f, 0, 1)),
                             w->texts ? w->texts[wrap(i, w->n)] : text, false);
        }
        vulkui_pop_clip(ui);
        return *value != old;
}

float vulkui_time_picker_height(const VulkUI *ui)
{
        return vulkui_is_glass(ui) ? WHEEL_ROWS * vulkui_dp(ui, WHEEL_ROW) :
                                     vulkui_dp(ui, 396);
}

static bool glass_time(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUITime *time,
                       const VulkUITimePicker *o)
{
        const char *const half[] = { o->am ? o->am : "AM",
                                     o->pm ? o->pm : "PM" };
        /* as it is said: after 12 comes 1 */
        static const char *const hours12[] = {
                "12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"
        };
        int columns = o->hours24 ? 2 : 3;
        int hour = o->hours24 ? time->hour : time->hour % 12;
        int pm = time->hour >= 12, minute = time->minute;
        float w = fminf(r.w, vulkui_dp(ui, 280));
        VulkUIRect line;
        bool changed;

        r = vulkui_middle(r, w, r.h);
        line = vulkui_middle(r, w, vulkui_dp(ui, WHEEL_ROW));
        vulkui_draw_rect(ui, line, line.h / 2, glass_theme(ui)->fill);
        changed = wheel(ui, vulkui_sub_id(id, 1),
                        vulkui_split(r, 0, columns, 0),
                        &(Wheel){ .n = o->hours24 ? 24 : 12,
                                  .turns = true,
                                  .two = true,
                                  .texts = o->hours24 ? NULL : hours12 },
                        &hour);
        changed |=
                wheel(ui, vulkui_sub_id(id, 2), vulkui_split(r, 1, columns, 0),
                      &(Wheel){ .n = 60, .turns = true, .two = true }, &minute);
        if (!o->hours24)
                changed |= wheel(ui, vulkui_sub_id(id, 3),
                                 vulkui_split(r, 2, columns, 0),
                                 &(Wheel){ .n = 2, .texts = half }, &pm);
        if (changed)
                *time = (VulkUITime){ o->hours24 ? hour : hour + (pm ? 12 : 0),
                                      minute };
        return changed;
}

bool vulkui_time_picker(VulkUI *ui, VulkUIID id, VulkUIRect r, VulkUITime *time,
                        const VulkUITimePicker *o)
{
        static const VulkUITimePicker plain;

        o = o ? o : &plain;
        if (vulkui_is_glass(ui))
                return glass_time(ui, id, r, time, o);
        return m3_time_picker(
                ui, id, vulkui_middle(r, fminf(r.w, vulkui_dp(ui, 280)), r.h),
                time, o);
}

/* ---- in dialogs ---- */

/* what goes under both; false while there is no answer */
static VulkUIAnswer buttons(VulkUI *ui, VulkUIID id, VulkUIRect r,
                            const char *cancel, const char *confirm)
{
        const GlassTheme *t = glass_theme(ui);
        float gap = vulkui_dp(ui, 8);
        VulkUIAnswer answer = VULKUI_WAITING;

        r.y += r.h - vulkui_dp(ui, BUTTONS);
        r.h = vulkui_dp(ui, BUTTONS);
        if (glass_flat_button(ui, vulkui_sub_id(id, 11),
                              vulkui_split(r, 0, 2, gap),
                              cancel ? cancel : "Cancel", t->fill, t->label))
                answer = VULKUI_DISMISSED;
        if (glass_flat_button(
                    ui, vulkui_sub_id(id, 12), vulkui_split(r, 1, 2, gap),
                    confirm ? confirm : "OK", t->accent, t->on_accent))
                answer = VULKUI_CONFIRMED;
        return answer;
}

VulkUIAnswer vulkui_date_dialog(VulkUI *ui, VulkUIID id, VulkUIDate *date,
                                const VulkUIDatePicker *o)
{
        static const VulkUIDatePicker plain;
        VulkUIID draft = vulkui_sub_id(id, 10), inner = vulkui_sub_id(id, 13);
        float space = vulkui_dp(ui, 12) + vulkui_dp(ui, BUTTONS);
        VulkUIMemory *m;
        VulkUIDate now = *date;
        VulkUIAnswer answer;
        VulkUIRect r;

        o = o ? o : &plain;
        if (!vulkui_is_glass(ui))
                return (VulkUIAnswer)m3_date_dialog(ui, id, date, o);
        m = vulkui_remember(ui, draft);
        if (m && vulkui_layer_is_old(ui, id)) {
                now = (VulkUIDate){ m->i[0], m->i[1], m->i[2] };
        } else {
                m = vulkui_remember(ui, inner);
                if (m)
                        m->i[0] = 0; /* starts at its month again */
        }
        if (!vulkui_modal_begin(ui, id, VULKUI_DIALOG, vulkui_dp(ui, 320),
                                vulkui_date_picker_height(ui) + space, &r))
                return VULKUI_DISMISSED;
        vulkui_date_picker(ui, inner, r, &now, o);
        answer = buttons(ui, id, r, o->cancel, o->confirm);
        vulkui_modal_end(ui);
        m = vulkui_remember(ui, draft);
        if (m) {
                m->i[0] = now.year;
                m->i[1] = now.month;
                m->i[2] = now.day;
        }
        if (answer == VULKUI_CONFIRMED)
                *date = now;
        return answer;
}

VulkUIAnswer vulkui_time_dialog(VulkUI *ui, VulkUIID id, VulkUITime *time,
                                const VulkUITimePicker *o)
{
        static const VulkUITimePicker plain;
        VulkUIID draft = vulkui_sub_id(id, 10);
        float space = vulkui_dp(ui, 16) + vulkui_dp(ui, BUTTONS);
        VulkUIMemory *m;
        VulkUITime now = *time;
        VulkUIAnswer answer;
        VulkUIRect r, top;

        o = o ? o : &plain;
        if (!vulkui_is_glass(ui))
                return (VulkUIAnswer)m3_time_dialog(ui, id, time, o);
        m = vulkui_remember(ui, draft);
        if (m && vulkui_layer_is_old(ui, id))
                now = (VulkUITime){ m->i[0], m->i[1] };
        if (!vulkui_modal_begin(ui, id, VULKUI_DIALOG, vulkui_dp(ui, 280),
                                vulkui_time_picker_height(ui) + space, &r))
                return VULKUI_DISMISSED;
        top = r;
        top.h = vulkui_time_picker_height(ui);
        vulkui_time_picker(ui, vulkui_sub_id(id, 13), top, &now, o);
        answer = buttons(ui, id, r, o->cancel, o->confirm);
        vulkui_modal_end(ui);
        m = vulkui_remember(ui, draft);
        if (m) {
                m->i[0] = now.hour;
                m->i[1] = now.minute;
        }
        if (answer == VULKUI_CONFIRMED)
                *time = now;
        return answer;
}
