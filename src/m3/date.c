/* SPDX-License-Identifier: GPL-3.0-only */
/* DatePicker.kt, DateRangePicker.kt, DateInput.kt and DatePickerDialog.kt */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "m3.h"

#define CELL 48 /* dp, for a day */
#define WEEKS 6
#define SIDE 12 /* dp */
#define PICKER_WIDTH 360
#define PICKER_HEIGHT 512
#define FIRST_YEAR 1900
#define LAST_YEAR 2100

static const M3DatePicker plain;

/* ---- the calendar ---- */

/* days since the 1st of March of the year 0 (Gregorian) */
static long day_number(M3Date d)
{
        long y = d.month > 2 ? d.year : d.year - 1;
        long m = d.month > 2 ? d.month - 3 : d.month + 9;

        return 365 * y + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + d.day -
               1;
}

/* 0 is Sunday */
static int weekday(M3Date d)
{
        return (int)((day_number(d) + 3) % 7);
}

static int month_days(int year, int month)
{
        static const int days[] = { 31, 28, 31, 30, 31, 30,
                                    31, 31, 30, 31, 30, 31 };
        bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);

        return days[month - 1] + (month == 2 && leap);
}

static bool same(M3Date a, M3Date b)
{
        return a.year == b.year && a.month == b.month && a.day == b.day;
}

static bool is_date(M3Date d)
{
        return d.year > 0 && d.month >= 1 && d.month <= 12 && d.day >= 1 &&
               d.day <= month_days(d.year, d.month);
}

static bool allowed(const M3DatePicker *o, M3Date d)
{
        return (!o->min.year || day_number(d) >= day_number(o->min)) &&
               (!o->max.year || day_number(d) <= day_number(o->max));
}

/* months are counted from January of the first year */
static int first_year(const M3DatePicker *o)
{
        return o->min.year ? o->min.year : FIRST_YEAR;
}

static int month_count(const M3DatePicker *o)
{
        int last = o->max.year ? o->max.year : LAST_YEAR;

        return (last - first_year(o) + 1) * 12;
}

static int month_of(const M3DatePicker *o, M3Date d)
{
        int i = (d.year - first_year(o)) * 12 + d.month - 1, n = month_count(o);

        return i < 0 ? 0 : i >= n ? n - 1 : i;
}

static const char *month_name(const M3DatePicker *o, int month)
{
        static const char *const names[] = {
                "January",   "February", "March",    "April",
                "May",       "June",     "July",     "August",
                "September", "October",  "November", "December"
        };

        return o->months ? o->months[month] : names[month];
}

static void month_title(const M3DatePicker *o, int i, char *s, size_t size)
{
        snprintf(s, size, "%s %d", month_name(o, i % 12),
                 first_year(o) + i / 12);
}

/* "Aug 17, 2025" */
static void short_date(const M3DatePicker *o, M3Date d, bool year, char *s,
                       size_t size)
{
        const char *name = month_name(o, d.month - 1);
        int n = 0, letters = 0;

        /* three letters, that may have more than a byte each */
        while (name[n] != '\0' && letters < 3) {
                ++n;
                while (((unsigned char)name[n] & 0xC0) == 0x80)
                        ++n;
                ++letters;
        }
        if (year)
                snprintf(s, size, "%.*s %d, %d", n, name, d.day, d.year);
        else
                snprintf(s, size, "%.*s %d", n, name, d.day);
}

/* ---- days ---- */

typedef struct Choice {
        M3Date start, end; /* the second one, only in a range */
        bool range;
} Choice;

static void draw_weekdays(VulkUI *ui, VulkUIRect r, const M3DatePicker *o)
{
        static const char *const letters[] = {
                "S", "M", "T", "W", "T", "F", "S"
        };
        int i;

        for (i = 0; i < 7; ++i) {
                int day = (i + o->first_weekday) % 7;

                vulkui_label(ui, VULKUI_BODY_LARGE, vulkui_split(r, i, 7, 0),
                             VULKUI_CENTER, vulkui_theme(ui)->on_surface,
                             o->weekdays ? o->weekdays[day] : letters[day],
                             false);
        }
}

static bool draw_day(VulkUI *ui, VulkUIID id, VulkUIRect cell, M3Date d,
                     const M3DatePicker *o, bool on, bool between)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float size = vulkui_dp(ui, 40), alpha;
        VulkUIRect r = vulkui_middle(cell, size, size);
        bool enabled = allowed(o, d), clicked, today = same(d, o->today);
        VulkUIColor color = between ? t->on_secondary_container : t->on_surface;
        char text[4];

        clicked = vulkui_clicked(ui, id, cell) && enabled;
        alpha = m3_fraction(ui, id, PART_ON, on, VULKUI_SPRING_FLAT);
        if (today && !between)
                color = t->primary;
        if (alpha > 0)
                vulkui_draw_rect(ui, r, size / 2,
                                 vulkui_faded(t->primary, alpha));
        color = vulkui_mix(color, t->on_primary, alpha);
        if (today && !on)
                vulkui_draw_outline(ui, r, size / 2, vulkui_border(ui, 1),
                                    t->primary);
        if (enabled)
                vulkui_draw_state(ui, id, r, size / 2, color);
        else
                color = vulkui_faded(color, M3_DISABLED);
        snprintf(text, sizeof text, "%d", d.day % 100);
        vulkui_label(ui, VULKUI_BODY_LARGE, cell, VULKUI_CENTER, color, text,
                     false);
        return clicked;
}

/* what is behind the days between the first and the last one */
static void draw_range(VulkUI *ui, VulkUIRect r, int before, int days,
                       long first, const Choice *c)
{
        long from = day_number(c->start) - first;
        long to = day_number(c->end) - first;
        float w = r.w / 7, h = r.h / WEEKS, pad = vulkui_dp(ui, 4);
        VulkUIRect bar = { 0, 0, 0, h - 2 * pad };
        bool starts = from >= 0, ends = to < days;
        int row, a, b;

        if (from >= days || to < 0 || from == to)
                return;
        a = before + (starts ? (int)from : 0);
        b = before + (ends ? (int)to : days - 1);
        for (row = a / 7; row <= b / 7; ++row) {
                float x = row == a / 7 ? (float)(a % 7) * w : 0;
                float end = row == b / 7 ? (float)(b % 7 + 1) * w : r.w;

                if (row == a / 7 && starts)
                        x += w / 2;
                if (row == b / 7 && ends)
                        end -= w / 2;
                bar.x = r.x + x;
                bar.w = end - x;
                bar.y = r.y + (float)row * h + pad;
                vulkui_draw_rect(ui, bar, 0,
                                 vulkui_theme(ui)->secondary_container);
        }
}

/* returns whether *clicked was filled */
static bool draw_month(VulkUI *ui, VulkUIID id, VulkUIRect r, int month,
                       const M3DatePicker *o, const Choice *c, M3Date *clicked)
{
        M3Date d = { first_year(o) + month / 12, month % 12 + 1, 1 };
        int before = (weekday(d) - o->first_weekday + 7) % 7;
        int days = month_days(d.year, d.month);
        long first = day_number(d);
        bool hit = false, range = c->range && c->start.year && c->end.year;

        if (range)
                draw_range(ui, r, before, days, first, c);
        for (; d.day <= days; ++d.day) {
                int at = before + d.day - 1;
                long n = first + d.day - 1;
                VulkUIRect cell = { r.x + (float)(at % 7) * r.w / 7,
                                    r.y + (float)(at / 7) * r.h / WEEKS,
                                    r.w / 7, r.h / WEEKS };
                bool on = same(d, c->start) || (c->range && same(d, c->end));
                bool between = range && n >= day_number(c->start) &&
                               n <= day_number(c->end);

                if (draw_day(ui, m3_item(id, (int)(n % 1000000)), cell, d, o,
                             on, between)) {
                        *clicked = d;
                        hit = true;
                }
        }
        return hit;
}

/* ---- months, one after the other ---- */

/* where they are now: whole numbers while they are still */
static float pages(VulkUI *ui, VulkUIID id, VulkUIRect r, int *month, int n)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        float delta, speed, fast = vulkui_dp(ui, 400);

        if (!m)
                return (float)*month;
        if (vulkui_panned(ui, id, r, VULKUI_HORIZONTAL, &delta, &speed)) {
                m->f[1] =
                        vulkui_clamp(m->f[1] - delta / r.w, 0, (float)(n - 1));
                vulkui_spring_put(ui, id, PART_X, m->f[1], 0);
                return m->f[1];
        }
        if (speed != 0) {
                float to = roundf(m->f[1]);

                if (fabsf(speed) > fast)
                        to = speed < 0 ? ceilf(m->f[1]) : floorf(m->f[1]);
                *month = (int)to;
                vulkui_spring_put(ui, id, PART_X, m->f[1], -speed / r.w);
        }
        m->f[1] = vulkui_spring(ui, id, PART_X, (float)*month,
                                VULKUI_SPRING_FLAT);
        return m->f[1];
}

static bool draw_pages(VulkUI *ui, VulkUIID id, VulkUIRect r, int *month,
                       const M3DatePicker *o, const Choice *c, M3Date *clicked)
{
        int n = month_count(o), i;
        float at = pages(ui, vulkui_sub_id(id, 1), r, month, n);
        bool hit = false;

        vulkui_push_clip(ui, r);
        for (i = (int)floorf(at); i <= (int)ceilf(at); ++i) {
                VulkUIRect page = r;

                if (i < 0 || i >= n)
                        continue;
                page.x += ((float)i - at) * r.w;
                hit |= draw_month(ui, id, page, i, o, c, clicked);
        }
        vulkui_pop_clip(ui);
        return hit;
}

/* ---- years ---- */

/* over the days; returns the one that was clicked, or 0 */
static int draw_years(VulkUI *ui, VulkUIID id, VulkUIRect r, int year,
                      bool opened, const M3DatePicker *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID list = vulkui_sub_id(id, 2);
        int first = first_year(o), n = month_count(o) / 12, rows = (n + 2) / 3;
        float h = vulkui_dp(ui, 36), gap = vulkui_dp(ui, 16), top;
        VulkUIMemory *m = vulkui_remember(ui, list);
        VulkUIColumn c;
        int i, clicked = 0;

        if (opened && m) { /* the row before the one of this year */
                m->height = (float)rows * (h + gap) - gap;
                vulkui_scroll_to(ui, list,
                                 (float)((year - first) / 3 - 1) * (h + gap));
        }
        c = vulkui_scroll_begin(ui, list, r, gap);
        top = c.y;
        for (i = 0; i < n; ++i) {
                VulkUIRect cell = vulkui_split(r, i % 3, 3, 0), at;
                VulkUIID item = m3_item(list, i);
                bool on = first + i == year;
                bool now = first + i == o->today.year;
                VulkUIColor color = on  ? t->on_primary :
                                    now ? t->primary :
                                          t->on_surface_variant;
                char text[8];

                cell.y = top + (float)(i / 3) * (h + gap);
                cell.h = h;
                if (cell.y + h < r.y || cell.y > r.y + r.h)
                        continue;
                at = vulkui_middle(cell, vulkui_dp(ui, 72), h);
                if (vulkui_clicked(ui, item, at))
                        clicked = first + i;
                if (on)
                        vulkui_draw_rect(ui, at, h / 2, t->primary);
                else if (now)
                        vulkui_draw_outline(ui, at, h / 2, vulkui_border(ui, 1),
                                            t->primary);
                vulkui_draw_state(ui, item, at, h / 2, color);
                snprintf(text, sizeof text, "%d", first + i);
                vulkui_label(ui, VULKUI_BODY_LARGE, at, VULKUI_CENTER, color,
                             text, false);
        }
        c.y = top + (float)rows * (h + gap);
        vulkui_scroll_end(ui, list, &c);
        return clicked;
}

/* ---- typing ---- */

/* puts what is typed in the pattern: only the digits count */
static void fit_pattern(const char *pattern, char *text, size_t size)
{
        char digits[9], out[16];
        size_t n = 0, i = 0, k = 0;
        const char *s;

        for (s = text; *s != '\0' && n < 8; ++s)
                if (*s >= '0' && *s <= '9')
                        digits[n++] = *s;
        for (s = pattern; *s != '\0' && k < sizeof out - 1; ++s) {
                bool letter = *s == 'M' || *s == 'D' || *s == 'Y';

                if (i == n)
                        break;
                out[k++] = letter ? digits[i++] : *s;
        }
        out[k] = '\0';
        snprintf(text, size, "%s", out);
}

static M3Date read_date(const char *pattern, const char *text)
{
        M3Date d = { 0, 0, 0 }, none = { 0, 0, 0 };

        for (; *pattern != '\0'; ++pattern, ++text) {
                int digit = *text - '0';

                if (*text == '\0')
                        return none;
                if (*pattern == 'Y')
                        d.year = d.year * 10 + digit;
                else if (*pattern == 'M')
                        d.month = d.month * 10 + digit;
                else if (*pattern == 'D')
                        d.day = d.day * 10 + digit;
        }
        return is_date(d) ? d : none;
}

static void write_date(const char *pattern, M3Date d, char *text, size_t size)
{
        char all[32];
        const char *year = all, *month = all + 4, *day = all + 6;
        size_t k = 0;

        snprintf(all, sizeof all, "%04d%02d%02d", d.year % 10000, d.month % 100,
                 d.day % 100);
        for (; *pattern != '\0' && k < size - 1; ++pattern)
                text[k++] = *pattern == 'Y' ? *year++ :
                            *pattern == 'M' ? *month++ :
                            *pattern == 'D' ? *day++ :
                                              *pattern;
        text[k] = '\0';
}

static bool draw_input(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Date *date,
                       const M3DatePicker *o)
{
        const char *pattern = o->pattern ? o->pattern : "MM/DD/YYYY";
        VulkUIID field = vulkui_sub_id(id, 3);
        VulkUIMemory *m = vulkui_remember(ui, vulkui_sub_id(id, 4));
        M3TextField look = { .outlined = true,
                             .label = o->label ? o->label : "Date",
                             .placeholder = pattern,
                             .input = VULKUI_INPUT_CODE };
        char text[16] = "", *kept;
        M3Date now;
        bool changed;

        if (!m)
                return false;
        kept = (char *)m->f; /* what is being typed */
        memcpy(text, kept, sizeof text);
        text[sizeof text - 1] = '\0';
        now = read_date(pattern, text);
        if (is_date(*date) && !same(now, *date))
                write_date(pattern, *date, text, sizeof text);
        now = read_date(pattern, text);
        if (strlen(text) >= strlen(pattern) &&
            (!now.year || !allowed(o, now))) {
                look.error = true;
                look.supporting = o->error ? o->error : "Invalid date";
        }
        r.x += vulkui_dp(ui, 24);
        r.w -= vulkui_dp(ui, 48);
        r.y += vulkui_dp(ui, 10);
        r.h = 0;
        changed = m3_text_field(ui, field, r, text, sizeof text, &look);
        if (changed)
                fit_pattern(pattern, text, sizeof text);
        m = vulkui_remember(ui, vulkui_sub_id(id, 4));
        if (m)
                memcpy(m->f, text, sizeof text);
        if (!changed)
                return false;
        now = read_date(pattern, text);
        if (now.year && !allowed(o, now))
                now.year = now.month = now.day = 0;
        if (same(now, *date))
                return false;
        *date = now;
        return true;
}

/* ---- the picker ---- */

/* the title, the date and the button that changes how it is asked; returns the
 * height */
static float draw_header(VulkUI *ui, VulkUIID id, VulkUIRect r,
                         const char *title, const char *headline,
                         const M3DatePicker *o, bool range, bool *input)
{
        const VulkUITheme *t = vulkui_theme(ui);
        float h = vulkui_dp(ui, range ? 128 : 120), size = vulkui_dp(ui, 40);
        VulkUIFont font = range ? VULKUI_TITLE_LARGE : VULKUI_HEADLINE_LARGE;
        float left = vulkui_dp(ui, range ? 64 : 24);
        VulkUIRect at = { r.x + left, r.y + vulkui_dp(ui, 16),
                          r.w - left - vulkui_dp(ui, 12), vulkui_dp(ui, 20) };
        VulkUIRect line = { r.x, r.y + h - vulkui_dp(ui, 1), r.w,
                            vulkui_dp(ui, 1) };

        if (range)
                at.y = r.y;
        vulkui_label(ui, VULKUI_LABEL_LARGE, at, VULKUI_LEFT,
                     t->on_surface_variant, title, false);
        at.h = vulkui_line_height(ui, font);
        at.y = line.y - vulkui_dp(ui, 12) - at.h;
        if (!o->no_input) /* in the middle of what the button takes */
                at.y = line.y - vulkui_dp(ui, 12) - vulkui_dp(ui, 48) +
                       floorf((vulkui_dp(ui, 48) - at.h) / 2 + 0.5f);
        if (!o->no_input && !range)
                at.w -= vulkui_dp(ui, 48);
        vulkui_label(ui, font, at, VULKUI_LEFT, t->on_surface_variant, headline,
                     false);
        if (!o->no_input && !range) {
                VulkUIRect button = { r.x + r.w - vulkui_dp(ui, 12 + 44),
                                      line.y - vulkui_dp(ui, 12 + 44), size,
                                      size };

                M3IconButton look = { .content = t->on_surface_variant };

                if (m3_icon_button(ui, vulkui_sub_id(id, 5), button,
                                   (*input ? VULKUI_ICON_DATE_RANGE :
                                             VULKUI_ICON_EDIT) |
                                           VULKUI_ICON_FILLED,
                                   &look))
                        *input = !*input;
        }
        vulkui_draw_rect(ui, line, 0, t->outline_variant);
        return h;
}

/* "August 2025" with an arrow, and the ones to go to other months */
static void draw_navigation(VulkUI *ui, VulkUIID id, VulkUIRect r, int *month,
                            bool *years, const M3DatePicker *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID button = vulkui_sub_id(id, 6);
        float icon = vulkui_dp(ui, 24), size = vulkui_dp(ui, 40), turned;
        float touch = vulkui_dp(ui, 48);
        VulkUIRect at = r, label;
        char text[64];
        int i;

        month_title(o, *month, text, sizeof text);
        at.h = size;
        /* in the middle of what can be touched, that is in the middle too */
        at.y += floorf((r.h - touch) / 2 + 0.5f) +
                floorf((touch - size) / 2 + 0.5f);
        at.w = vulkui_text_width(ui, VULKUI_LABEL_LARGE, text) +
               vulkui_dp(ui, 12 + 8 + 24 + 12);
        if (vulkui_clicked(ui, button, at))
                *years = !*years;
        vulkui_draw_state(ui, button, at, size / 2, t->on_surface_variant);
        label = at;
        label.x += vulkui_dp(ui, 12);
        vulkui_label(ui, VULKUI_LABEL_LARGE, label, VULKUI_LEFT,
                     t->on_surface_variant, text, false);
        turned = *years ? VULKUI_PI : 0;
        vulkui_icon_at(ui, VULKUI_ICON_ARROW_DROP_DOWN,
                       at.x + at.w - vulkui_dp(ui, 12) - icon / 2,
                       at.y + size / 2, icon, turned, t->on_surface);
        if (*years)
                return;
        for (i = 0; i < 2; ++i) {
                M3IconButton look = { .content = t->on_surface_variant,
                                      .disabled =
                                              i ? *month + 1 >= month_count(o) :
                                                  *month <= 0 };

                at.w = size;
                at.x = r.x + r.w - vulkui_dp(ui, i ? 44 : 92);
                if (m3_icon_button(ui, vulkui_sub_id(id, 7 + (uint32_t)i), at,
                                   i ? VULKUI_ICON_CHEVRON_RIGHT :
                                       VULKUI_ICON_CHEVRON_LEFT,
                                   &look))
                        *month += i ? 1 : -1;
        }
}

enum { READY, MONTH, YEARS, INPUT, SCROLLED };

static bool draw_calendar(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Date *date,
                          const M3DatePicker *o, int *month, bool *years)
{
        float cell = vulkui_dp(ui, CELL), side = vulkui_dp(ui, SIDE), open;
        Choice c = { .start = *date };
        bool opened = !*years, hit;
        VulkUIRect at;
        M3Date d;

        r.x += side;
        r.w -= 2 * side;
        at = r;
        at.h = vulkui_dp(ui, 56);
        draw_navigation(ui, id, at, month, years, o);
        opened = opened && *years;
        at.y += at.h;
        at.h = cell;
        draw_weekdays(ui, at, o);
        at.y += cell;
        at.h = cell * WEEKS;
        hit = draw_pages(ui, id, at, month, o, &c, &d) && !*years;

        open = m3_fraction(ui, id, PART_OPEN, *years, VULKUI_SPRING_FLAT);
        if (open > 0) {
                float alpha = *years ? 0.6f + 0.4f * open :
                                       m3_fraction(ui, id, PART_FADE, *years,
                                                   VULKUI_SPRING_FLAT_FAST);
                VulkUIRect all = { r.x - side, r.y + vulkui_dp(ui, 56),
                                   r.w + 2 * side, 0 };
                VulkUIRect line = all, list = r;
                VulkUIMark mark = vulkui_mark(ui);
                int year;

                m3_fraction(ui, id, PART_FADE, *years, VULKUI_SPRING_FLAT_FAST);
                all.h = (cell * (WEEKS + 1)) * open;
                vulkui_clicked(ui, vulkui_sub_id(id, 9), all);
                vulkui_push_clip(ui, all);
                vulkui_draw_rect(ui, all, 0,
                                 vulkui_theme(ui)->surface_container_high);
                list.y = all.y;
                list.h = cell * (WEEKS + 1) - vulkui_dp(ui, 1);
                year = draw_years(ui, id, list, first_year(o) + *month / 12,
                                  opened, o);
                line.h = fmaxf(1, roundf(vulkui_dp(ui, 1)));
                line.y = all.y + all.h - line.h;
                line.h = m3_line(ui);
                vulkui_draw_rect(ui, line, 0,
                                 vulkui_theme(ui)->outline_variant);
                vulkui_pop_clip(ui);
                if (alpha < 1)
                        vulkui_change(ui, mark,
                                      &(VulkUIChange){ .fade = 1 - alpha });
                if (year && *years) {
                        *years = false;
                        *month = (year - first_year(o)) * 12 + *month % 12;
                        vulkui_spring_put(ui, vulkui_sub_id(id, 1), PART_X,
                                          (float)*month, 0);
                }
        }
        if (hit && !same(d, *date)) {
                *date = d;
                return true;
        }
        return false;
}

bool m3_date_picker(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Date *date,
                    const M3DatePicker *o)
{
        VulkUIMemory *m = vulkui_remember(ui, id);
        const char *headline;
        bool years, input, changed;
        char text[64];
        VulkUIMark mark;
        int month;
        float in;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, PICKER_WIDTH),
                       vulkui_dp(ui, PICKER_HEIGHT));
        if (!m)
                return false;
        if (!m->i[READY]) { /* starts at the date, or else today */
                M3Date at = is_date(*date) ? *date : o->today;

                m->i[READY] = 1;
                m->i[MONTH] = at.year ? month_of(o, at) : month_count(o) / 2;
                m->i[YEARS] = 0;
                m->i[INPUT] = o->input;
        }
        month = m->i[MONTH];
        years = m->i[YEARS];
        input = m->i[INPUT];

        headline = o->headline;
        if (!headline && is_date(*date))
                short_date(o, *date, true, text, sizeof text);
        else if (!headline)
                snprintf(text, sizeof text, "%s",
                         input ? "Entered date" : "Selected date");
        r.y += draw_header(ui, id, r, o->title ? o->title : "Select date",
                           headline ? headline : text, o, false, &input);
        in = m3_fraction(ui, id, PART_MORE, input, VULKUI_SPRING_FLAT);
        in = input ? in : 1 - in;
        mark = vulkui_mark(ui);
        if (input) {
                changed = draw_input(ui, id, r, date, o);
                if (changed && is_date(*date))
                        month = month_of(o, *date);
        } else {
                changed = draw_calendar(ui, id, r, date, o, &month, &years);
        }
        if (in < 1) /* one comes from below, the other from above */
                vulkui_change(
                        ui, mark,
                        &(VulkUIChange){ .dy = (1 - in) *
                                               vulkui_dp(ui, input ? 160 : -48),
                                         .fade = 1 - in });
        m = vulkui_remember(ui, id);
        if (m) {
                m->i[MONTH] = month;
                m->i[YEARS] = years;
                m->i[INPUT] = input;
        }
        return changed;
}

M3Answer m3_date_dialog(VulkUI *ui, VulkUIID id, M3Date *date,
                        const M3DatePicker *o)
{
        VulkUIID picker = vulkui_sub_id(id, 1), kept = vulkui_sub_id(id, 2);
        VulkUIMemory *m;
        M3Answer answer = M3_WAITING;
        VulkUIRect r;
        M3Date d;
        float x, y, h;
        bool input;

        o = o ? o : &plain;
        if (!vulkui_layer_is_old(ui, id)) { /* forgets the last time */
                m = vulkui_remember(ui, picker);
                if (m)
                        m->i[READY] = 0;
                m = vulkui_remember(ui, kept);
                if (m) {
                        m->i[0] = date->year;
                        m->i[1] = date->month;
                        m->i[2] = date->day;
                }
                m = vulkui_remember(ui, vulkui_sub_id(picker, 4));
                if (m)
                        memset(m->f, 0, sizeof m->f);
        }
        m = vulkui_remember(ui, picker);
        input = m && (m->i[READY] ? m->i[INPUT] : o->input);
        h = m3_size(ui, picker, PART_H, vulkui_dp(ui, input ? 280 : 568),
                    VULKUI_SPRING_FLAT);
        if (!vulkui_panel_begin(ui, id, VULKUI_DIALOG, 0, 0,
                                vulkui_dp(ui, PICKER_WIDTH), h, &r))
                return M3_DISMISSED;
        m = vulkui_remember(ui, kept);
        d.year = m ? m->i[0] : 0;
        d.month = m ? m->i[1] : 0;
        d.day = m ? m->i[2] : 0;
        vulkui_push_clip(ui, r);
        m3_date_picker(ui, picker, r, &d, o);
        m = vulkui_remember(ui, kept);
        if (m) {
                m->i[0] = d.year;
                m->i[1] = d.month;
                m->i[2] = d.day;
        }
        x = r.x + r.w - vulkui_dp(ui, 6);
        y = r.y + h - vulkui_dp(ui, 8 + 24);
        if (m3_text_button(ui, vulkui_sub_id(id, 3), &x, y,
                           o->confirm ? o->confirm : "OK",
                           vulkui_theme(ui)->primary))
                answer = M3_CONFIRMED;
        x -= vulkui_dp(ui, 8);
        if (m3_text_button(ui, vulkui_sub_id(id, 4), &x, y,
                           o->cancel ? o->cancel : "Cancel",
                           vulkui_theme(ui)->primary))
                answer = M3_DISMISSED;
        vulkui_pop_clip(ui);
        vulkui_modal_end(ui);
        if (answer == M3_CONFIRMED && is_date(d))
                *date = d;
        return answer;
}

/* ---- ranges ---- */

bool m3_date_range_picker(VulkUI *ui, VulkUIID id, VulkUIRect r, M3Date *start,
                          M3Date *end, const M3DatePicker *o)
{
        const VulkUITheme *t = vulkui_theme(ui);
        VulkUIID list = vulkui_sub_id(id, 1);
        VulkUIMemory *m = vulkui_remember(ui, list);
        float cell = vulkui_dp(ui, CELL), side = vulkui_dp(ui, SIDE), top, one;
        Choice c = { *start, *end, true };
        char a[32] = "Start date", b[32] = "End date", text[72];
        bool input = false, hit = false;
        VulkUIColumn col;
        VulkUIRect at;
        M3Date d = { 0, 0, 0 };
        int i, n;

        o = o ? o : &plain;
        r = m3_natural(r, vulkui_dp(ui, PICKER_WIDTH), vulkui_dp(ui, 568));
        n = month_count(o);
        if (is_date(*start))
                short_date(o, *start, false, a, sizeof a);
        if (is_date(*end))
                short_date(o, *end, false, b, sizeof b);
        snprintf(text, sizeof text, "%s - %s", a, b);
        r.w = fmaxf(r.w, 7 * vulkui_dp(ui, 40) + 2 * side);
        at = r;
        top = draw_header(ui, id, at, o->title ? o->title : "Select dates",
                          o->headline ? o->headline : text, o, true, &input);
        at.x += side;
        at.w -= 2 * side;
        at.y += top;
        at.h = cell;
        draw_weekdays(ui, at, o);
        at.y += cell;
        at.h = r.y + r.h - at.y;

        one = vulkui_dp(ui, 48) + cell * WEEKS;
        if (m && !m->i[READY]) {
                M3Date first = is_date(*start) ? *start : o->today;

                m->i[READY] = 1;
                m->height = (float)n * one;
                vulkui_scroll_to(ui, list,
                                 first.year ? (float)month_of(o, first) * one :
                                              0);
        }
        col = vulkui_scroll_begin(ui, list, at, 0);
        top = col.y;
        for (i = (int)((at.y - top) / one); i < n; ++i) {
                VulkUIRect month = { at.x, top + (float)i * one, at.w, 0 };

                if (month.y > at.y + at.h)
                        break;
                month_title(o, i, text, sizeof text);
                month.y += vulkui_dp(ui, 20);
                month.h = vulkui_dp(ui, 20);
                month.x += vulkui_dp(ui, 12);
                vulkui_label(ui, VULKUI_TITLE_SMALL, month, VULKUI_LEFT,
                             t->on_surface_variant, text, false);
                month.x = at.x;
                month.y += vulkui_dp(ui, 28);
                month.h = cell * WEEKS;
                hit |= draw_month(ui, id, month, i, o, &c, &d);
        }
        col.y = top + (float)n * one;
        vulkui_scroll_end(ui, list, &col);
        if (!hit)
                return false;
        if (is_date(*start) && !is_date(*end) &&
            day_number(d) >= day_number(*start)) {
                *end = d;
        } else {
                *start = d;
                end->year = end->month = end->day = 0;
        }
        return true;
}
