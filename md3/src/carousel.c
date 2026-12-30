/* SPDX-License-Identifier: GPL-3.0-only */
/* carousel/: Arrangement.kt, KeylineList.kt, Keylines.kt, Strategy.kt and
 * KeylineSnapPosition.kt */
#include <float.h>
#include <math.h>
#include <string.h>

#include "m3.h"

#define MAX_KEYS 24
#define MAX_STEPS 8
#define SMALL_MIN 40.f /* dp */
#define SMALL_MAX 56.f
#define ANCHOR 10.f

/* A keyline is a place of the carousel where the items have a certain size. An
 * item between two of them has a size between the ones of both. */
typedef struct Key {
        float size;
        float at; /* center */
        float plain; /* the center if all the items had the same size */
        float cut; /* how much of it is outside */
        bool anchor; /* outside: what comes in starts there */
} Key;

typedef struct Keys {
        Key k[MAX_KEYS];
        int n, pivot;
        int first, last; /* the large ones */
} Keys;

/* From the usual keylines to the ones at the start, or at the end, of the
 * carousel, where the large items go to the side. */
typedef struct Steps {
        Keys k[MAX_STEPS];
        int n;
        float at[MAX_STEPS]; /* from 0 to 1 */
        float distance; /* pixels of scrolling */
} Steps;

typedef struct Plan {
        Steps start, end;
        float space, gap;
} Plan;

/* ---- how many items of each size ---- */

typedef struct Sizes {
        float small, medium, large;
        int smalls, mediums, larges;
        float cost;
} Sizes;

static Sizes fit(float space, float gap, Sizes want, float min, float max,
                 int priority)
{
        Sizes s = want;
        float room, delta, n;

        room = space - (float)(s.larges + s.mediums + s.smalls - 1) * gap;
        s.small = vulkui_clamp(s.small, min, max);
        delta = room - s.large * (float)s.larges - s.medium * (float)s.mediums -
                s.small * (float)s.smalls;
        if (s.smalls > 0 && delta > 0)
                s.small += fminf(delta / (float)s.smalls, max - s.small);
        else if (s.smalls > 0 && delta < 0)
                s.small += fmaxf(delta / (float)s.smalls, min - s.small);
        if (s.smalls == 0)
                s.small = 0;
        n = (float)s.larges + (float)s.mediums / 2;
        s.large =
                (room - ((float)s.smalls + (float)s.mediums / 2) * s.small) / n;
        s.medium = (s.large + s.small) / 2;
        if (s.mediums > 0 && s.large != want.large) {
                float target = (want.large - s.large) * (float)s.larges;
                float some = fminf(fabsf(target),
                                   s.medium * 0.1f * (float)s.mediums);

                if (target < 0)
                        some = -some;
                s.medium -= some / (float)s.mediums;
                s.large += some / (float)s.larges;
        }

        s.cost = fabsf(want.large - s.large) * (float)priority;
        /* from the largest to the smallest one, or it does not count */
        if ((s.larges > 0 && s.smalls > 0 && s.mediums > 0 &&
             !(s.large > s.medium && s.medium > s.small)) ||
            (s.larges > 0 && s.smalls > 0 && !(s.large > s.small)))
                s.cost = FLT_MAX;
        return s;
}

/* the one whose large items are closest to the wanted size */
static Sizes arrange(const VulkUI *ui, float space, float gap, float item,
                     int smalls, int mediums, int fewest_mediums)
{
        float min = vulkui_dp(ui, SMALL_MIN), max = vulkui_dp(ui, SMALL_MAX);
        Sizes want = { 0 }, best = { 0 };
        int fewest, most, larges, m, priority = 1;

        want.large = fminf(item, space);
        want.small = vulkui_clamp(want.large / 3, min, max);
        want.medium = (want.large + want.small) / 2;
        most = (int)ceilf(space / want.large);
        fewest = (int)floorf((space - want.medium * (float)mediums -
                              (mediums ? max : min) * (float)smalls) /
                             want.large);
        fewest = fewest > 1 ? fewest : 1;
        best.cost = -1;
        for (larges = most; larges >= fewest; --larges)
                for (m = mediums; m >= fewest_mediums; --m) {
                        Sizes s = want;

                        s.larges = larges;
                        s.mediums = m;
                        s.smalls = smalls;
                        s = fit(space, gap, s, min, max, priority++);
                        if (best.cost < 0 || s.cost < best.cost)
                                best = s;
                        if (best.cost == 0)
                                return best;
                }
        return best;
}

/* ---- keylines ---- */

static void add(Keys *l, float size, bool anchor)
{
        if (l->n < MAX_KEYS) {
                memset(&l->k[l->n], 0, sizeof l->k[l->n]);
                l->k[l->n].size = size;
                l->k[l->n++].anchor = anchor;
        }
}

static float cut(const Key *k, float space)
{
        float a = k->at - k->size / 2, b = k->at + k->size / 2;

        if (a < 0 && b > 0)
                return -a;
        return a < space && b > space ? b - space : 0;
}

static void find_large(Keys *l)
{
        float size = 0;
        int i;

        l->first = 0;
        for (i = 0; i < l->n; ++i)
                if (!l->k[i].anchor && l->k[i].size > size) {
                        l->first = i;
                        size = l->k[i].size;
                }
        l->last = l->first;
        while (l->last < l->n - 1 && l->k[l->last + 1].size == size)
                ++l->last;
}

/* the others go around one of them */
static void place(Keys *l, int pivot, float at, float space, float gap)
{
        float large, pos, plain;
        int i;

        find_large(l);
        large = l->k[l->first].size;
        l->pivot = pivot;
        l->k[pivot].at = l->k[pivot].plain = at;
        pos = plain = at - large / 2 - gap;
        for (i = pivot - 1; i >= 0; --i) {
                l->k[i].at = pos - l->k[i].size / 2;
                l->k[i].plain = plain - large / 2;
                pos -= l->k[i].size + gap;
                plain -= large + gap;
        }
        pos = plain = at + large / 2 + gap;
        for (i = pivot + 1; i < l->n; ++i) {
                l->k[i].at = pos + l->k[i].size / 2;
                l->k[i].plain = plain + large / 2;
                pos += l->k[i].size + gap;
                plain += large + gap;
        }
        for (i = 0; i < l->n; ++i)
                l->k[i].cut = cut(&l->k[i], space);
}

static Keys moved(const Keys *from, int src, int dst, float space, float gap)
{
        int dir = src > dst ? 1 : -1, i;
        float by = (from->k[src].size - from->k[src].cut + gap) * (float)dir;
        Keys l = *from;
        Key k = l.k[src];

        for (i = src; i < l.n - 1; ++i)
                l.k[i] = l.k[i + 1];
        for (i = l.n - 1; i > dst; --i)
                l.k[i] = l.k[i - 1];
        l.k[dst] = k;
        place(&l, from->pivot + dir, from->k[from->pivot].at + by, space, gap);
        return l;
}

/* the first one that is not an anchor, and the last one */
#define FIRST 1
#define LAST(l) ((l)->n - 2)

static void start_steps(Steps *s, const Keys *usual, float space, float gap)
{
        const Key *large = &usual->k[usual->first];
        int i, n = usual->first - FIRST;

        s->k[0] = *usual;
        s->n = 1;
        if (large->at - large->size / 2 >= 0 && usual->first == FIRST)
                return;
        if (n <= 0 && large->cut > 0) {
                s->k[s->n++] = moved(usual, 0, 0, space, gap);
                return;
        }
        for (i = 0; i < n && s->n < MAX_STEPS; ++i) {
                const Keys *last = &s->k[s->n - 1];
                float before = usual->k[FIRST + i - 1].size;
                int to = last->last;

                while (to < last->n - 1 && last->k[to].size != before)
                        ++to;
                s->k[s->n] = moved(last, FIRST, to - 1, space, gap);
                ++s->n;
        }
}

static void end_steps(Steps *s, const Keys *usual, float space, float gap)
{
        const Key *large = &usual->k[usual->last];
        int i, n = LAST(usual) - usual->last;

        s->k[0] = *usual;
        s->n = 1;
        if (large->at + large->size / 2 <= space && usual->last == LAST(usual))
                return;
        if (n <= 0 && large->cut > 0) {
                s->k[s->n++] = moved(usual, 0, 0, space, gap);
                return;
        }
        for (i = 0; i < n && s->n < MAX_STEPS; ++i) {
                const Keys *last = &s->k[s->n - 1];
                float after = usual->k[LAST(usual) - i + 1].size;
                int to = last->first - 1;

                while (to > 0 && last->k[to].size != after)
                        --to;
                to = to < 0 ? 0 : to;
                s->k[s->n] = moved(last, LAST(usual), to + 1, space, gap);
                ++s->n;
        }
}

static float plain_at(const Keys *l, bool start)
{
        return start ? l->k[0].plain : -l->k[l->n - 1].plain;
}

static void measure(Steps *s, bool start)
{
        int i;

        s->distance = fmaxf(0, plain_at(&s->k[s->n - 1], start) -
                                       plain_at(&s->k[0], start));
        s->at[0] = 0;
        for (i = 1; i < s->n; ++i)
                s->at[i] = i == s->n - 1 || s->distance == 0 ?
                                   1 :
                                   (plain_at(&s->k[i], start) -
                                    plain_at(&s->k[0], start)) /
                                           s->distance;
}

/* ---- the styles ---- */

static float medium_of_uncontained(float smallest, float large, float rest)
{
        float size = fmaxf(rest * 1.5f, smallest), limit = large * 0.85f;

        if (size > limit)
                size = fminf(fmaxf(limit, rest * 1.2f), large);
        return size;
}

static Keys usual_keys(const VulkUI *ui, float space, float gap, float item,
                       int n, M3CarouselStyle style)
{
        float anchor = vulkui_dp(ui, ANCHOR), left = anchor, at;
        Sizes s = { 0 };
        Keys l = { .n = 0 };
        bool center = style == M3_CENTERED_HERO && n >= 3;
        int i, before = 0;

        if (style == M3_UNCONTAINED) {
                float large = fminf(item + gap, space), rest;

                s.large = large;
                s.larges = (int)fmaxf(1, floorf(space / large));
                rest = space - (float)s.larges * large;
                s.mediums = rest > 0;
                s.medium = medium_of_uncontained(anchor, large, rest);
                left = fmaxf(fminf(anchor, item), s.medium / 2);
        } else if (style == M3_MULTI_BROWSE) {
                int smalls = space >= vulkui_dp(ui, 2 * SMALL_MIN), over;

                s = arrange(ui, space, gap, item, smalls, 1, 0);
                over = s.larges + s.mediums + s.smalls - n;
                if (over > 0 && s.smalls > 0) {
                        s = arrange(ui, space, gap, item, 0, s.mediums,
                                    s.mediums);
                }
        } else {
                int smalls = n <= 1 ? 0 : center ? 2 : 1;

                if (space < vulkui_dp(ui, SMALL_MIN) * ((float)smalls + 1.25f))
                        smalls = 0;
                s = arrange(ui, space, gap, item, smalls, 0, 0);
                center = center && smalls == 2;
        }

        add(&l, left, true);
        if (center) {
                before = s.smalls / 2;
                s.smalls -= before;
                for (i = 0; i < before; ++i)
                        add(&l, s.small, false);
        }
        /* leaves room for the others */
        for (i = 0; i < s.larges && l.n < MAX_KEYS - 6; ++i)
                add(&l, s.large, false);
        for (i = 0; i < s.mediums; ++i)
                add(&l, s.medium, false);
        for (i = 0; i < s.smalls; ++i)
                add(&l, s.small, false);
        add(&l, anchor, true);
        find_large(&l);
        at = s.large / 2;
        if (center) /* as many at one side as at the other */
                at += (float)before * (s.small + gap);
        place(&l, l.first, at, space, gap);
        return l;
}

static Plan plan(const VulkUI *ui, float space, float gap, float item, int n,
                 M3CarouselStyle style)
{
        Keys usual = usual_keys(ui, space, gap, item, n, style);
        Plan p = { .space = space, .gap = gap };

        start_steps(&p.start, &usual, space, gap);
        end_steps(&p.end, &usual, space, gap);
        measure(&p.start, true);
        measure(&p.end, false);
        return p;
}

/* ---- scrolling ---- */

static Keys between(const Keys *a, const Keys *b, float t)
{
        Keys l = *a;
        int i;

        for (i = 0; i < l.n; ++i) {
                l.k[i].size = vulkui_lerp(l.k[i].size, b->k[i].size, t);
                l.k[i].at = vulkui_lerp(l.k[i].at, b->k[i].at, t);
                l.k[i].plain = vulkui_lerp(l.k[i].plain, b->k[i].plain, t);
        }
        return l;
}

static Keys keys_at(const Plan *p, float offset, float limit)
{
        const Steps *s = &p->start;
        float end = fmaxf(0, limit - p->end.distance), t;
        int i;

        offset = fmaxf(offset, 0);
        if (offset >= s->distance && offset <= end)
                return s->k[0];
        if (offset > end) {
                s = &p->end;
                t = limit > end ? fminf((offset - end) / (limit - end), 1) : 1;
                /* too few items: from one end to the other */
                if (end < 0.01f && p->start.n == 2 && s->n == 2)
                        return between(&p->start.k[1], &s->k[1], t);
        } else {
                t = 1 - offset / fmaxf(s->distance, 1e-3f);
        }
        if (s->n == 1)
                return s->k[0];
        for (i = 1; i < s->n - 1 && t > s->at[i]; ++i)
                ;
        t = (t - s->at[i - 1]) / fmaxf(s->at[i] - s->at[i - 1], 1e-3f);
        return between(&s->k[i - 1], &s->k[i], vulkui_clamp(t, 0, 1));
}

/* where an item stops */
static float stop_of(const Plan *p, int i, int n, float limit)
{
        const Keys *l = &p->start.k[0];
        float size = l->k[l->first].size, at;
        int large = l->last - l->first + 1, step;

        at = l->k[l->first].plain - size / 2;
        if (i < p->start.n) {
                l = &p->start.k[p->start.n - 1 - i];
                at = l->k[l->first].plain - size / 2;
        }
        if (i >= n - p->end.n && n > large) {
                step = p->end.n - 1 - (n - 1 - i);
                l = &p->end.k[step < 0 ? 0 : step];
                at = l->k[l->last].plain - size / 2;
        }
        return vulkui_clamp((float)i * (size + p->gap) - at, 0, limit);
}

static int closest(const Plan *p, float offset, int n, float limit)
{
        float best = FLT_MAX;
        int i, found = 0;

        for (i = 0; i < n; ++i) {
                float d = fabsf(stop_of(p, i, n, limit) - offset);

                if (d < best) {
                        best = d;
                        found = i;
                }
        }
        return found;
}

/* takes an item to its place when nobody is moving them */
static void snap(VulkUI *ui, VulkUIID id, VulkUIID list, const Plan *p, int n,
                 float limit)
{
        VulkUIMemory *m = vulkui_remember(ui, list);
        float offset, speed, to;
        int page;
        bool moving;

        if (!m)
                return;
        offset = m->offset;
        speed = m->fling;
        moving = ui->held == list && ui->real.down;
        m->fling = 0;
        m = vulkui_remember(ui, id);
        if (!m)
                return;
        if (moving) {
                if (!m->i[0])
                        m->i[1] = closest(p, offset, n, limit);
                m->i[0] = 1; /* a finger has it */
                return;
        }
        if (m->i[0] == 1 || m->f[0] != offset) { /* let go, or a wheel */
                page = closest(p, offset, n, limit);
                if (m->i[0] == 1 && fabsf(speed) > vulkui_dp(ui, 400)) {
                        /* no more than one at a time */
                        page = m->i[1] + (speed > 0 ? 1 : -1);
                        page = page < 0 ? 0 : page >= n ? n - 1 : page;
                }
                m->i[0] = 2;
                m->i[1] = page;
                vulkui_spring_put(ui, id, PART_X, offset, speed);
        }
        if (m->i[0] == 2) {
                to = stop_of(p, m->i[1], n, limit);
                offset = vulkui_spring(ui, id, PART_X, to, VULKUI_SPRING_FLAT);
                offset = vulkui_clamp(offset, 0, limit);
                if (offset == to)
                        m->i[0] = 0;
                vulkui_scroll_to(ui, list, offset);
                m = vulkui_remember(ui, id);
        }
        if (m)
                m->f[0] = offset;
}

/* ---- drawing ---- */

M3Slides m3_carousel(VulkUI *ui, VulkUIID id, VulkUIRect r, int n,
                     const M3Carousel *o)
{
        static const M3Carousel plain;
        VulkUIID list = vulkui_sub_id(id, 1);
        float item, gap, limit, scroll;
        M3Slides s = { .i = -1, .clicked = -1, .id = id, .area = r, .n = n };
        Plan p;
        Keys l;
        int i;

        o = o ? o : &plain;
        item = vulkui_dp(ui, o->item > 0 ? o->item : 186);
        if (o->item <= 0 &&
            (o->style == M3_HERO || o->style == M3_CENTERED_HERO))
                item = r.w;
        gap = vulkui_dp(ui, o->gap > 0 ? o->gap : 8);
        p = plan(ui, r.w, gap, item, n, o->style);
        l = p.start.k[0];
        s.size = l.k[l.first].size;
        s.gap = gap;
        s.radius = vulkui_dp(ui, o->radius > 0 ? o->radius : 28);

        vulkui_scroll_row_begin(ui, list, r, 0);
        scroll = (float)n * (s.size + gap) - gap;
        limit = fmaxf(0, scroll - r.w);
        if (o->style != M3_UNCONTAINED)
                snap(ui, id, list, &p, n, limit);
        s.offset = vulkui_scroll_offset(ui, list, NULL);
        l = keys_at(&p, s.offset, limit);
        s.key_count = l.n;
        for (i = 0; i < l.n; ++i) {
                s.keys[i][0] = l.k[i].size;
                s.keys[i][1] = l.k[i].at;
                s.keys[i][2] = l.k[i].plain;
        }
        return s;
}

/* its size and its center */
static void item_at(const M3Slides *s, int i, float *size, float *at)
{
        float plain = (float)i * (s->size + s->gap) + s->size / 2 - s->offset;
        int b = 0, a = s->key_count - 1, j;
        float t = 1;

        for (j = s->key_count - 1; j >= 0; --j)
                if (s->keys[j][2] < plain) {
                        b = j;
                        break;
                }
        for (j = 0; j < s->key_count; ++j)
                if (s->keys[j][2] >= plain) {
                        a = j;
                        break;
                }
        if (a != b)
                t = (plain - s->keys[b][2]) / (s->keys[a][2] - s->keys[b][2]);
        *size = vulkui_lerp(s->keys[b][0], s->keys[a][0], t);
        *at = vulkui_lerp(s->keys[b][1], s->keys[a][1], t);
        if (a == b) /* far away */
                *at += plain - s->keys[a][2];
}

bool m3_next_slide(VulkUI *ui, M3Slides *s)
{
        VulkUIID list = vulkui_sub_id(s->id, 1);
        VulkUIRow row = { 0 };

        if (s->i >= 0) {
                vulkui_draw_state(ui, m3_item(s->id, s->i), s->seen,
                                  fminf(s->radius, s->seen.w / 2),
                                  vulkui_theme(ui)->on_surface);
                vulkui_pop_clip(ui);
        }
        while (++s->i < s->n) {
                float size, at;

                item_at(s, s->i, &size, &at);
                s->seen = s->whole = s->area;
                s->seen.x += at - size / 2;
                s->seen.w = size;
                s->whole.x += at - s->size / 2;
                s->whole.w = s->size;
                if (s->seen.x + size <= s->area.x ||
                    s->seen.x >= s->area.x + s->area.w)
                        continue;
                if (vulkui_clicked(ui, m3_item(s->id, s->i), s->seen))
                        s->clicked = s->i;
                vulkui_push_round_clip(ui, s->seen,
                                       fminf(s->radius, s->seen.w / 2));
                return true;
        }
        row.x = s->area.x - floorf(s->offset);
        row.used = (float)s->n * (s->size + s->gap) - s->gap;
        vulkui_scroll_row_end(ui, list, &row);
        return false;
}
