/* SPDX-License-Identifier: GPL-3.0-only */
/* Shapes and clips. They only fill a list; gpu_frame.c draws it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

/* larger than any screen */
#define FAR 1e6f

static const VulkUIClip no_clip = { .rect = { -FAR, -FAR, 2 * FAR, 2 * FAR },
                                    .round = { 0, 0, -1, -1 } };

static const VulkUIClip *current_clip(const VulkUI *ui)
{
        int n = ui->clip_count < MAX_CLIPS ? ui->clip_count : MAX_CLIPS;

        return n > 0 ? &ui->clips[n - 1] : &no_clip;
}

VulkUIRect vulkui_clip(const VulkUI *ui)
{
        return current_clip(ui)->rect;
}

/* ---- lists ---- */

void vulkui_list_free(VulkUIList *l)
{
        free(l->vertices);
        free(l->indices);
        free(l->draws);
        free(l->written);
        free(l->letters);
        memset(l, 0, sizeof *l);
}

void vulkui_list_clear(VulkUIList *l)
{
        l->vertex_count = l->index_count = l->draw_count = 0;
        l->written_count = l->letter_count = 0;
}

/* the triangles from now on use another clip or image */
static void next_draw(VulkUI *ui, VulkUIImage image)
{
        VulkUIList *l = ui->out;
        VulkUIDraw *d;

        if (l->draw_count > 0 && l->draws[l->draw_count - 1].count == 0)
                --l->draw_count;
        if (!vulkui_grow((void **)&l->draws, &l->draw_cap, l->draw_count,
                         sizeof *l->draws))
                return;
        d = &l->draws[l->draw_count++];
        d->first = (uint32_t)l->index_count;
        d->count = 0;
        d->clip = *current_clip(ui);
        d->image = image;
        d->glass = false;
        d->behind = (VulkUIRect){ 0 };
}

void vulkui_draw_begin(VulkUI *ui)
{
        ui->out = &ui->screen;
        ui->clip_count = 0;
        vulkui_list_clear(ui->out);
        next_draw(ui, 0);
}

VulkUIMark vulkui_mark(VulkUI *ui)
{
        VulkUIMark m;

        next_draw(ui, 0);
        m.vertex = ui->out->vertex_count;
        m.draw = ui->out->draw_count - 1;
        return m;
}

/* room for some vertices and triangles; false without memory */
static bool reserve(VulkUIList *l, size_t vertices, size_t indices)
{
        return l->draw_count > 0 &&
               vulkui_reserve((void **)&l->vertices, &l->vertex_cap,
                              l->vertex_count + vertices,
                              sizeof *l->vertices) &&
               vulkui_reserve((void **)&l->indices, &l->index_cap,
                              l->index_count + indices, sizeof *l->indices);
}

void vulkui_list_append(VulkUI *ui, const VulkUIList *from)
{
        VulkUIList *l = ui->out;
        uint32_t vertex = (uint32_t)l->vertex_count;
        uint32_t index = (uint32_t)l->index_count;
        size_t letters = l->letter_count, i;

        if (from->draw_count == 0 ||
            !reserve(l, from->vertex_count, from->index_count) ||
            !vulkui_reserve((void **)&l->draws, &l->draw_cap,
                            l->draw_count + from->draw_count, sizeof *l->draws))
                return;
        if (from->vertex_count > 0)
                memcpy(l->vertices + vertex, from->vertices,
                       from->vertex_count * sizeof *l->vertices);
        for (i = 0; i < from->index_count; ++i)
                l->indices[index + i] = from->indices[i] + vertex;
        for (i = 0; i < from->draw_count; ++i) {
                l->draws[l->draw_count] = from->draws[i];
                l->draws[l->draw_count++].first += index;
        }
        l->vertex_count += from->vertex_count;
        l->index_count += from->index_count;

        if (from->letter_count == 0 ||
            !vulkui_reserve((void **)&l->letters, &l->letter_cap,
                            letters + from->letter_count, 1) ||
            !vulkui_reserve((void **)&l->written, &l->written_cap,
                            l->written_count + from->written_count,
                            sizeof *l->written))
                return;
        memcpy(l->letters + letters, from->letters, from->letter_count);
        l->letter_count += from->letter_count;
        for (i = 0; i < from->written_count; ++i) {
                VulkUIWritten w = from->written[i];

                w.text += letters;
                w.vertex += vertex;
                l->written[l->written_count++] = w;
        }
}

/* ---- clips ---- */

static VulkUIRect intersection(VulkUIRect a, VulkUIRect b)
{
        float x = fmaxf(a.x, b.x), y = fmaxf(a.y, b.y);
        float x1 = fminf(a.x + a.w, b.x + b.w);
        float y1 = fminf(a.y + a.h, b.y + b.h);
        VulkUIRect both = { x, y, fmaxf(0, x1 - x), fmaxf(0, y1 - y) };

        return both;
}

static void push(VulkUI *ui, VulkUIClip c)
{
        /* deeper ones are only counted, so that the pops still match */
        if (ui->clip_count < MAX_CLIPS)
                ui->clips[ui->clip_count] = c;
        ++ui->clip_count;
        next_draw(ui, 0);
}

void vulkui_push_clip(VulkUI *ui, VulkUIRect r)
{
        VulkUIClip c = *current_clip(ui);

        c.rect = intersection(c.rect, r);
        push(ui, c);
}

/* no corner larger than what fits */
static void fit_radii(VulkUIRect r, const float radii[4], float out[4])
{
        float max = fmaxf(0, fminf(r.w, r.h) / 2);
        int i;

        for (i = 0; i < 4; ++i)
                out[i] = vulkui_clamp(radii[i], 0, max);
}

void vulkui_push_corner_clip(VulkUI *ui, VulkUIRect r, const float radii[4])
{
        VulkUIClip c = *current_clip(ui);

        c.rect = intersection(c.rect, r);
        c.round = r;
        fit_radii(r, radii, c.radii);
        push(ui, c);
}

void vulkui_push_round_clip(VulkUI *ui, VulkUIRect r, float radius)
{
        float radii[4] = { radius, radius, radius, radius };

        vulkui_push_corner_clip(ui, r, radii);
}

void vulkui_pop_clip(VulkUI *ui)
{
        if (ui->clip_count > 0)
                --ui->clip_count;
        next_draw(ui, 0);
}

/* ---- shapes ---- */

static bool out_of_sight(const VulkUI *ui, VulkUIRect r)
{
        VulkUIRect clip = vulkui_clip(ui);

        return r.x > clip.x + clip.w || r.x + r.w < clip.x ||
               r.y > clip.y + clip.h || r.y + r.h < clip.y;
}

/* v has what is common to the four corners; uv: top left and bottom right */
static void quad(VulkUI *ui, VulkUIRect r, const float uv[4], VulkUIVertex v)
{
        static const uint32_t corners[6] = { 0, 1, 2, 2, 1, 3 };
        VulkUIList *l = ui->out;
        uint32_t base = (uint32_t)l->vertex_count;
        int i;

        if (out_of_sight(ui, r) || !reserve(l, 4, 6))
                return;
        for (i = 0; i < 4; ++i) {
                v.x = r.x + (i & 1 ? r.w : 0);
                v.y = r.y + (i & 2 ? r.h : 0);
                v.u = uv[i & 1 ? 2 : 0];
                v.v = uv[i & 2 ? 3 : 1];
                l->vertices[l->vertex_count++] = v;
        }
        for (i = 0; i < 6; ++i)
                l->indices[l->index_count++] = base + corners[i];
        l->draws[l->draw_count - 1].count += 6;
}

/* more: pixels around it, besides the one of the smooth edge */
static void shape(VulkUI *ui, VulkUIRect r, const float radii[4],
                  VulkUIColor color, VulkUIMode mode, const float params[4],
                  float more)
{
        VulkUIVertex v = {
                .hw = r.w / 2, .hh = r.h / 2, .color = color, .mode = mode
        };
        float x = v.hw + 1 + more, y = v.hh + 1 + more;
        float uv[4] = { -x, -y, x, y };

        if (r.w <= 0 || r.h <= 0 || color >> 24 == 0)
                return;
        fit_radii(r, radii, v.radii);
        if (params)
                memcpy(v.params, params, sizeof v.params);
        quad(ui, vulkui_inset(r, -1 - more), uv, v);
}

static void same_radii(VulkUI *ui, VulkUIRect r, float radius, float border,
                       VulkUIColor color, VulkUIMode mode)
{
        float radii[4] = { radius, radius, radius, radius };
        float params[4] = { border, 0, 0, 0 };

        shape(ui, r, radii, color, mode, params, 0);
}

void vulkui_draw_rect(VulkUI *ui, VulkUIRect r, float radius, VulkUIColor color)
{
        same_radii(ui, r, radius, 0, color, MODE_SHAPE);
}

void vulkui_draw_corners(VulkUI *ui, VulkUIRect r, const float radii[4],
                         VulkUIColor color)
{
        shape(ui, r, radii, color, MODE_SHAPE, NULL, 0);
}

void vulkui_draw_smooth(VulkUI *ui, VulkUIRect r, const float radii[4],
                        VulkUIColor top, VulkUIColor bottom)
{
        /* measured in an iPhone: 1.2 radii long. With less space than that it
         * goes back to a circle, the one of a round end. */
        float more = 0.2f, sides[4][2] = { { radii[0] + radii[1], r.w },
                                           { radii[2] + radii[3], r.w },
                                           { radii[0] + radii[3], r.h },
                                           { radii[1] + radii[2], r.h } };
        VulkUIVertex v = {
                .hw = r.w / 2, .hh = r.h / 2, .color = top, .mode = MODE_SHAPE
        };
        float uv[4] = { -v.hw - 1, -v.hh - 1, v.hw + 1, v.hh + 1 };
        size_t first = ui->out->vertex_count;
        int i;

        if (r.w <= 0 || r.h <= 0)
                return;
        for (i = 0; i < 4; ++i)
                if (sides[i][0] > 0)
                        more = fminf(more, sides[i][1] / sides[i][0] - 1);
        for (i = 0; i < 4; ++i)
                v.radii[i] = fminf(radii[i] * (1 + more), fminf(r.w, r.h));
        v.params[1] = more > 0 ? 2 + 2 * more : 0; /* the exponent */
        quad(ui, vulkui_inset(r, -1), uv, v);
        for (i = 2; first + (size_t)i < ui->out->vertex_count && i < 4; ++i)
                ui->out->vertices[first + (size_t)i].color = bottom;
}

void vulkui_draw_gradient(VulkUI *ui, VulkUIRect r, float radius,
                          const VulkUIColor colors[4])
{
        float radii[4] = { radius, radius, radius, radius };
        size_t first = ui->out->vertex_count, i;

        /* the color here only has to be seen: the real ones come after */
        shape(ui, r, radii, vulkui_rgb(0xFFFFFF), MODE_SHAPE, NULL, 0);
        for (i = 0; first + i < ui->out->vertex_count && i < 4; ++i)
                ui->out->vertices[first + i].color = colors[i];
}

void vulkui_draw_outline(VulkUI *ui, VulkUIRect r, float radius, float border,
                         VulkUIColor color)
{
        same_radii(ui, r, radius, border, color, MODE_SHAPE);
}

void vulkui_draw_border(VulkUI *ui, VulkUIRect r, const float radii[4],
                        float border, VulkUIColor color)
{
        float params[4] = { border, 0, 0, 0 };

        shape(ui, r, radii, color, MODE_SHAPE, params, 0);
}

void vulkui_draw_circle(VulkUI *ui, float x, float y, float radius,
                        VulkUIColor color)
{
        vulkui_draw_ring(ui, x, y, radius, 0, color);
}

void vulkui_draw_ring(VulkUI *ui, float x, float y, float radius, float border,
                      VulkUIColor color)
{
        VulkUIRect r = { x - radius, y - radius, radius * 2, radius * 2 };

        same_radii(ui, r, radius, border, color, MODE_SHAPE);
}

void vulkui_draw_circle_part(VulkUI *ui, float x, float y, float radius,
                             VulkUIRect clip, VulkUIColor color)
{
        VulkUIVertex v = { .hw = radius,
                           .hh = radius,
                           .radii = { radius, radius, radius, radius },
                           .color = color,
                           .mode = MODE_SHAPE };
        float uv[4] = { clip.x, clip.y, clip.x + clip.w, clip.y + clip.h };
        VulkUIRect r = { x + clip.x, y + clip.y, clip.w, clip.h };

        quad(ui, r, uv, v);
}

void vulkui_draw_shades(VulkUI *ui, VulkUIRect r, float radius, float hue)
{
        same_radii(ui, r, radius, 0, vulkui_rgb(vulkui_hsv_to_rgb(hue, 1, 1)),
                   MODE_SHADES);
}

void vulkui_draw_hues(VulkUI *ui, VulkUIRect r, float radius)
{
        same_radii(ui, r, radius, 0, vulkui_rgb(0xFFFFFF), MODE_HUES);
}

void vulkui_draw_arc(VulkUI *ui, float x, float y, float radius,
                     float thickness, float start, float sweep,
                     VulkUIColor color)
{
        float half = thickness / 2, size = radius + half + 1;
        VulkUIVertex v = { .hw = size,
                           .hh = size,
                           .radii = { radius },
                           .params = { half, start, sweep },
                           .color = color,
                           .mode = MODE_ARC };
        VulkUIRect r = { x - size, y - size, size * 2, size * 2 };
        float uv[4] = { -size, -size, size, size };

        if (sweep < 0) {
                v.params[1] += sweep;
                v.params[2] = -sweep;
        }
        quad(ui, r, uv, v);
}

void vulkui_draw_glyph(VulkUI *ui, VulkUIRect r, const float uv[4],
                       VulkUIColor color)
{
        VulkUIVertex v = { .color = color, .mode = MODE_TEXT };

        quad(ui, r, uv, v);
}

void vulkui_draw_ripple(VulkUI *ui, VulkUIRect r, const float radii[4], float x,
                        float y, float radius, float grain, VulkUIColor color)
{
        float params[4] = { radius, x, y, grain };

        shape(ui, r, radii, color, MODE_RIPPLE, params, 0);
}

void vulkui_draw_image(VulkUI *ui, VulkUIImage image, VulkUIRect r,
                       float radius)
{
        vulkui_draw_image_tinted(ui, image, r, radius, vulkui_rgb(0xFFFFFF));
}

void vulkui_draw_image_tinted(VulkUI *ui, VulkUIImage image, VulkUIRect r,
                              float radius, VulkUIColor color)
{
        float radii[4] = { radius, radius, radius, radius };
        float params[4] = { 0, 0, 1, 1 }, wide;
        uint32_t w, h;

        if (!vulkui_image_size(ui, image, &w, &h) || r.w <= 0 || r.h <= 0 ||
            out_of_sight(ui, r))
                return;
        /* the part of the image with the proportions of the rectangle */
        wide = r.w / r.h * (float)h / (float)w;
        if (wide > 1) {
                params[1] = 0.5f - 0.5f / wide;
                params[3] = 1 - params[1];
        } else {
                params[0] = 0.5f - 0.5f * wide;
                params[2] = 1 - params[0];
        }
        next_draw(ui, image);
        shape(ui, r, radii, color, MODE_IMAGE, params, 0);
        next_draw(ui, 0);
}

/* ---- glass ---- */

static void center_of(VulkUIRect r, float out[4])
{
        out[0] = r.x + r.w / 2;
        out[1] = r.y + r.h / 2;
        out[2] = r.w / 2;
        out[3] = r.h / 2;
}

void vulkui_draw_glass(VulkUI *ui, VulkUIRect r, float radius,
                       const VulkUIGlass *g)
{
        VulkUIVertex v = { .color = g->tint | 0xff000000u, .mode = MODE_GLASS };
        const VulkUIRect b = g->other;
        const bool two = b.w > 0 && b.h > 0;
        const float zero[4] = { 0 };
        VulkUIList *l = ui->out;
        VulkUIRect all = r;
        VulkUIDraw *d;
        VulkUILens *lens;

        if (r.w <= 0 || r.h <= 0)
                return;
        next_draw(ui, 0);
        if (l->draw_count == 0)
                return;
        d = &l->draws[l->draw_count - 1];
        lens = &d->lens;
        memset(lens, 0, sizeof *lens);
        d->glass = true;
        d->dim = vulkui_clamp(g->dim, 0, 0.99f);
        center_of(r, lens->first);
        lens->form[0] = vulkui_clamp(radius, 0, fminf(r.w, r.h) / 2);
        lens->form[3] = vulkui_clamp(g->bevel, 1, fminf(r.w, r.h) / 2);
        if (two) {
                center_of(b, lens->second);
                lens->form[1] =
                        vulkui_clamp(g->other_radius, 0, fminf(b.w, b.h) / 2);
                lens->form[2] = g->melt;
                all.x = fminf(r.x, b.x);
                all.y = fminf(r.y, b.y);
                all.w = fmaxf(r.x + r.w, b.x + b.w) - all.x;
                all.h = fmaxf(r.y + r.h, b.y + b.h) - all.y;
        }
        lens->optics[0] = g->refraction;
        lens->optics[1] = g->dispersion;
        lens->optics[2] = g->blur;
        lens->optics[3] = g->saturation > 0 ? g->saturation : 1;
        lens->light[0] = g->shine;
        lens->light[1] = g->shadow;
        lens->light[2] = g->shadow_alpha;
        lens->light[3] = (float)(g->tint >> 24) / 255;
        quad(ui, vulkui_inset(all, -2 - g->shadow * 1.25f - lens->form[2] / 4),
             zero, v);
        next_draw(ui, 0);
}

static void change_lens(VulkUILens *l, const VulkUIChange *c, float sx,
                        float sy)
{
        float *both[] = { l->first, l->second }, k = fminf(sx, sy);
        int i;

        for (i = 0; i < 2; ++i) {
                both[i][0] = c->x + (both[i][0] - c->x) * sx + c->dx;
                both[i][1] = c->y + (both[i][1] - c->y) * sy + c->dy;
                both[i][2] *= sx;
                both[i][3] *= sy;
        }
        for (i = 0; i < 4; ++i)
                l->form[i] *= k;
        l->optics[0] *= k;
        l->light[1] *= k;
}

/* ---- shadows ---- */

/* The two shadows of Android, as Skia draws them. The light is a disc over the
 * top of the window: what is near it covers it from behind (ambient), and what
 * is far from the center gets a shadow a bit to the side (spot). dp: */
#define LIGHT_HEIGHT 600
#define LIGHT_RADIUS 800
#define AMBIENT 0.039f
#define SPOT 0.19f

void vulkui_draw_corner_shadow(VulkUI *ui, VulkUIRect r, const float radii[4],
                               float z)
{
        float height = vulkui_dp_exact(ui, LIGHT_HEIGHT);
        float outside = z * 0.5f, falloff = outside * (1 + z / 128);
        float ratio = z / (height - z);
        float blur = vulkui_dp_exact(ui, LIGHT_RADIUS) * ratio;
        float cx = r.x + r.w / 2, cy = r.y + r.h / 2, scale = 1 + ratio;
        float ambient[4] = { outside, fmaxf(falloff - outside, 0.01f), 0, 0 };
        float spot[4] = { blur, blur, 0, 0 }, round[4];
        VulkUIRect s = { 0, 0, r.w * scale, r.h * scale };
        VulkUIColor color = ui->shadow;
        int i;

        if (z < 0.05f)
                return;
        /* transparent colors, so that a theme can change it */
        shape(ui, r, radii, vulkui_with_alpha(color, AMBIENT), MODE_SHADOW,
              ambient, outside);
        s.x = cx + ratio * (cx - ui->frame.width / 2) - s.w / 2;
        s.y = cy + ratio * cy - s.h / 2;
        for (i = 0; i < 4; ++i)
                round[i] = radii[i] * scale;
        shape(ui, s, round, vulkui_with_alpha(color, SPOT), MODE_SHADOW, spot,
              blur);
}

void vulkui_draw_shadow(VulkUI *ui, VulkUIRect r, float radius, float elevation)
{
        float radii[4] = { radius, radius, radius, radius };

        vulkui_draw_corner_shadow(ui, r, radii, elevation);
}

/* ---- triangles ---- */

bool vulkui_mesh(VulkUI *ui, size_t vertices, size_t indices,
                 VulkUIVertex **first, uint32_t **first_index, uint32_t *base)
{
        VulkUIList *l = ui->out;

        if (!reserve(l, vertices, indices))
                return false;
        *first = l->vertices + l->vertex_count;
        *first_index = l->indices + l->index_count;
        *base = (uint32_t)l->vertex_count;
        l->vertex_count += vertices;
        l->index_count += indices;
        l->draws[l->draw_count - 1].count += (uint32_t)indices;
        return true;
}

void vulkui_mesh_vertex(VulkUIVertex *v, float x, float y, float cover,
                        VulkUIColor color)
{
        memset(v, 0, sizeof *v);
        v->x = x;
        v->y = y;
        v->u = cover;
        v->color = color;
        v->mode = MODE_MESH;
}

/* ---- changing what was drawn ---- */

VulkUIColor vulkui_faded(VulkUIColor c, float alpha)
{
        return (c & 0xffffff) | (uint32_t)((float)(c >> 24) * alpha + 0.5f)
                                        << 24;
}

static void change_vertex(VulkUIVertex *v, const VulkUIChange *c, float sx,
                          float sy, float cosine, float sine)
{
        float x = (v->x - c->x) * sx, y = (v->y - c->y) * sy;
        float k = fminf(sx, sy);
        int i;

        v->x = c->x + x * cosine - y * sine + c->dx;
        v->y = c->y + x * sine + y * cosine + c->dy;
        if (c->fade > 0)
                v->color = vulkui_faded(v->color, 1 - c->fade);
        if (v->mode == MODE_TEXT || v->mode == MODE_MESH ||
            (sx == 1 && sy == 1))
                return;
        v->u *= sx;
        v->v *= sy;
        v->hw *= sx;
        v->hh *= sy;
        for (i = 0; i < 4; ++i)
                v->radii[i] *= k;
        if (v->mode == MODE_IMAGE)
                return;
        v->params[0] *= k;
        if (v->mode == MODE_SHADOW || v->mode == MODE_RIPPLE)
                v->params[1] *= k;
        if (v->mode == MODE_RIPPLE)
                v->params[2] *= k;
}

static void change_rect(VulkUIRect *r, const VulkUIChange *c, float sx,
                        float sy)
{
        r->x = c->x + (r->x - c->x) * sx + c->dx;
        r->y = c->y + (r->y - c->y) * sy + c->dy;
        r->w *= sx;
        r->h *= sy;
}

/* clips and glasses do not turn */
void vulkui_change(VulkUI *ui, VulkUIMark from, const VulkUIChange *c)
{
        VulkUIList *l = ui->out;
        float sx = c->sx != 0 ? c->sx : 1, sy = c->sy != 0 ? c->sy : 1;
        float cosine = cosf(c->angle), sine = sinf(c->angle);
        size_t i;
        int k;

        for (i = from.vertex; i < l->vertex_count; ++i)
                change_vertex(&l->vertices[i], c, sx, sy, cosine, sine);
        for (i = from.draw; i < l->draw_count; ++i) {
                VulkUIClip *clip = &l->draws[i].clip;

                if (l->draws[i].glass)
                        change_lens(&l->draws[i].lens, c, sx, sy);
                /* the clips from before do not move with it */
                if (memcmp(&clip->rect, &current_clip(ui)->rect,
                           sizeof clip->rect) != 0)
                        change_rect(&clip->rect, c, sx, sy);
                if (clip->round.w < 0 ||
                    memcmp(&clip->round, &current_clip(ui)->round,
                           sizeof clip->round) == 0)
                        continue;
                change_rect(&clip->round, c, sx, sy);
                for (k = 0; k < 4; ++k)
                        clip->radii[k] *= fminf(sx, sy);
        }
        next_draw(ui, 0);
}
