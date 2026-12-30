/* SPDX-License-Identifier: GPL-3.0-only */
/* Values that move by themselves until they get where they should be. */
#include <math.h>

#include "internal.h"

/* The two motion schemes of Material 3. */
static const struct {
        float damping, stiffness;
} springs[2][6] = {
        { [VULKUI_SPRING] = { 0.8f, 380 },
          [VULKUI_SPRING_FAST] = { 0.6f, 800 },
          [VULKUI_SPRING_SLOW] = { 0.8f, 200 },
          [VULKUI_SPRING_FLAT] = { 1, 1600 },
          [VULKUI_SPRING_FLAT_FAST] = { 1, 3800 },
          [VULKUI_SPRING_FLAT_SLOW] = { 1, 800 } },
        { [VULKUI_SPRING] = { 0.9f, 700 },
          [VULKUI_SPRING_FAST] = { 0.9f, 1400 },
          [VULKUI_SPRING_SLOW] = { 0.9f, 300 },
          [VULKUI_SPRING_FLAT] = { 1, 1600 },
          [VULKUI_SPRING_FLAT_FAST] = { 1, 3800 },
          [VULKUI_SPRING_FLAT_SLOW] = { 1, 800 } },
};

#define CLOSE 0.002f

/* The position of a damped spring after some time, without small steps: it is
 * the solution of x'' = -k x - 2 d sqrt(k) x'. */
void vulkui_spring_step(float *value, float *velocity, float damping,
                        float stiffness, float dt)
{
        float w = sqrtf(stiffness), x = *value, v = *velocity;
        float decay = expf(-damping * w * dt);

        if (damping >= 1) {
                float b = v + w * x;

                *value = (x + b * dt) * decay;
                *velocity = (b - w * (x + b * dt)) * decay;
        } else {
                float f = w * sqrtf(1 - damping * damping);
                float b = (v + damping * w * x) / f;
                float c = cosf(f * dt), s = sinf(f * dt);
                float now = x * c + b * s;

                *value = now * decay;
                *velocity = decay * (f * (b * c - x * s) - damping * w * now);
        }
}

static void move(VulkUIMotion *m, float target, float damping, float stiffness,
                 float dt)
{
        m->value -= target;
        vulkui_spring_step(&m->value, &m->velocity, damping, stiffness, dt);
        m->value += target;
}

/* the value, making it if it is new */
static VulkUIMotion *find(VulkUI *ui, VulkUIID id, int part, bool *new_one)
{
        VulkUIMotion *m;
        size_t i, n = ui->motion_count;

        *new_one = false;
        /* they are asked for in the same order in every frame */
        for (i = 0; i < n; ++i) {
                m = &ui->motions[(ui->motion_hint + i) % n];
                if (m->id == id && m->part == part) {
                        ui->motion_hint = (ui->motion_hint + i + 1) % n;
                        return m;
                }
        }
        if (!vulkui_grow((void **)&ui->motions, &ui->motion_cap, n,
                         sizeof *ui->motions))
                return NULL;
        *new_one = true;
        m = &ui->motions[ui->motion_count++];
        m->id = id;
        m->part = part;
        m->velocity = m->age = 0;
        m->seen = false;
        return m;
}

float vulkui_spring_from(VulkUI *ui, VulkUIID id, int part, float from,
                         float target, VulkUISpring kind)
{
        bool new_one;
        VulkUIMotion *m = find(ui, id, part, &new_one);

        if (!m)
                return target;
        if (new_one)
                m->value = from;
        else if (!m->seen) /* only once a frame */
                move(m, target, springs[ui->theme.calm][kind].damping,
                     springs[ui->theme.calm][kind].stiffness, ui->dt);
        m->seen = true;
        if (ui->still || (fabsf(m->value - target) < CLOSE &&
                          fabsf(m->velocity) < CLOSE * 10)) {
                m->value = target;
                m->velocity = 0;
        } else {
                vulkui_animate(ui);
        }
        return m->value;
}

float vulkui_spring(VulkUI *ui, VulkUIID id, int part, float target,
                    VulkUISpring kind)
{
        return vulkui_spring_from(ui, id, part, target, target, kind);
}

void vulkui_spring_put(VulkUI *ui, VulkUIID id, int part, float value,
                       float velocity)
{
        bool new_one;
        VulkUIMotion *m = find(ui, id, part, &new_one);

        if (!m)
                return;
        m->value = value;
        m->velocity = velocity;
        m->seen = true;
}

/* ---- with a fixed time ---- */

/* x of a Bezier curve from 0 to 1; a and b are its control points */
static float bezier(float a, float b, float t)
{
        float u = 1 - t;

        return 3 * u * u * t * a + 3 * u * t * t * b + t * t * t;
}

float vulkui_bezier(const float c[4], float t)
{
        float low = 0, high = 1, at = t;
        int i;

        if (t <= 0 || t >= 1)
                return vulkui_clamp(t, 0, 1);
        for (i = 0; i < 16; ++i) {
                at = (low + high) / 2;
                if (bezier(c[0], c[2], at) < t)
                        low = at;
                else
                        high = at;
        }
        return bezier(c[1], c[3], at);
}

float vulkui_ease(VulkUIEasing easing, float t)
{
        static const float curves[][4] = {
                [VULKUI_LINEAR] = { 0, 0, 1, 1 },
                [VULKUI_EMPHASIZED] = { 0.2f, 0, 0, 1 },
                [VULKUI_EMPHASIZED_DECELERATE] = { 0.05f, 0.7f, 0.1f, 1 },
                [VULKUI_EMPHASIZED_ACCELERATE] = { 0.3f, 0, 0.8f, 0.15f },
                [VULKUI_STANDARD] = { 0.2f, 0, 0, 1 },
                [VULKUI_STANDARD_DECELERATE] = { 0, 0, 0, 1 },
                [VULKUI_STANDARD_ACCELERATE] = { 0.3f, 0, 1, 1 },
                [VULKUI_FAST_OUT_SLOW_IN] = { 0.4f, 0, 0.2f, 1 },
        };

        if (easing == VULKUI_LINEAR)
                return vulkui_clamp(t, 0, 1);
        return vulkui_bezier(curves[easing], t);
}

float vulkui_tween_from(VulkUI *ui, VulkUIID id, int part, float from,
                        float target, float seconds, VulkUIEasing easing)
{
        bool new_one;
        VulkUIMotion *m = find(ui, id, part, &new_one);

        if (!m)
                return target;
        if (new_one) {
                m->value = m->from = from;
                m->target = target;
        } else if (!m->seen) {
                m->age += ui->dt;
        }
        if (m->target != target) { /* from where it is now */
                m->from = m->value;
                m->target = target;
                m->age = 0;
        }
        m->seen = true;
        if (ui->still || m->age >= seconds) {
                m->value = target;
        } else if (m->from != target) {
                m->value = vulkui_lerp(m->from, target,
                                       vulkui_ease(easing, m->age / seconds));
                vulkui_animate(ui);
        }
        return m->value;
}

float vulkui_tween(VulkUI *ui, VulkUIID id, int part, float target,
                   float seconds, VulkUIEasing easing)
{
        return vulkui_tween_from(ui, id, part, target, target, seconds, easing);
}

void vulkui_set_animations(VulkUI *ui, bool on)
{
        ui->still = !on;
}

/* forgets what was not on the screen */
void vulkui_spring_end(VulkUI *ui)
{
        size_t i, n = 0;

        for (i = 0; i < ui->motion_count; ++i) {
                if (!ui->motions[i].seen)
                        continue;
                ui->motions[n] = ui->motions[i];
                ui->motions[n++].seen = false;
        }
        ui->motion_count = n;
        ui->motion_hint = 0;
}
