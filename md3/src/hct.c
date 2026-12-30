/* SPDX-License-Identifier: GPL-3.0-only AND Apache-2.0 */
/* Port of Google's material-color-utilities (Copyright 2021-2025 Google LLC) to
 * C. Licensed under the Apache License, Version 2.0; see LICENSE-APACHE. */
#include "hct.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
        double v[3];
} vec3;

static const double xyz_to_cam[3][3] = {
        { 0.401288, 0.650173, -0.051461 },
        { -0.250268, 1.204414, 0.045854 },
        { -0.002079, 0.048952, 0.953127 },
};
static const double srgb_to_xyz[3][3] = {
        { 0.41233895, 0.35762064, 0.18051042 },
        { 0.2126, 0.7152, 0.0722 },
        { 0.01932141, 0.11916382, 0.95034478 },
};
static const double white_d65[3] = { 95.047, 100.0, 108.883 };
static const double y_from_linear[3] = { 0.2126, 0.7152, 0.0722 };
static const double scaled_from_linear[3][3] = {
        { 0.001200833568784504, 0.002389694492170889, 0.0002795742885861124 },
        { 0.0005891086651375999, 0.0029785502573438758, 0.0003270666104008398 },
        { 0.00010146692491640572, 0.0005364214359186694,
          0.0032979401770712076 },
};
static const double linear_from_scaled[3][3] = {
        { 1373.2198709594231, -1100.4251190754821, -7.278681089101213 },
        { -271.815969077903, 559.6580465940733, -32.46047482791194 },
        { 1.9622899599665666, -57.173814538844006, 308.7233197812385 },
};

static double wrap(double d)
{
        d = fmod(d, 360);
        return d < 0 ? d + 360 : d;
}

static vec3 multiply(const double m[3][3], vec3 a)
{
        vec3 o;
        int i;

        for (i = 0; i < 3; ++i)
                o.v[i] = a.v[0] * m[i][0] + a.v[1] * m[i][1] + a.v[2] * m[i][2];
        return o;
}

static double sign(double x)
{
        return x < 0 ? -1 : x > 0;
}

/* ---- sRGB and L* ---- */

/* component from 0 to 255 to linear, 0 to 100 */
static double linearize(double c)
{
        c /= 255;
        return 100 *
               (c <= 0.040449936 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4));
}

static double delinearize(double c)
{
        c /= 100;
        return 255 *
               (c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1 / 2.4) - 0.055);
}

static vec3 linear_from_rgb(uint32_t rgb)
{
        vec3 o = { { linearize(rgb >> 16 & 255), linearize(rgb >> 8 & 255),
                     linearize(rgb & 255) } };

        return o;
}

static uint32_t rgb_from_linear(vec3 linear)
{
        uint32_t rgb = 0;
        int i;

        for (i = 0; i < 3; ++i) {
                double c = floor(delinearize(linear.v[i]) + 0.5);

                rgb = rgb << 8 | (uint32_t)fmin(fmax(c, 0), 255);
        }
        return rgb;
}

static double y_from_tone(double tone)
{
        double f = (tone + 16) / 116, cube = f * f * f;

        return 100 *
               (cube > 216.0 / 24389 ? cube : (116 * f - 16) / (24389.0 / 27));
}

static double lab_f(double t)
{
        return t > 216.0 / 24389 ? pow(t, 1.0 / 3) :
                                   (24389.0 / 27 * t + 16) / 116;
}

static double tone_from_y(double y)
{
        return 116 * lab_f(y / 100) - 16;
}

/* ---- CAM16, seen under the default conditions ---- */

typedef struct {
        double n, aw, nbb, c, nc, fl, z;
        double discount[3];
} conditions;

static double adapt(double x)
{
        double f = pow(fabs(x), 0.42);

        return sign(x) * 400 * f / (f + 27.13);
}

static double unadapt(double x)
{
        double base = fmax(0, 27.13 * fabs(x) / (400 - fabs(x)));

        return sign(x) * pow(base, 1 / 0.42);
}

static conditions get_view(void)
{
        conditions v = { 0 };
        double luminance = 200 / M_PI * y_from_tone(50) / 100;
        vec3 white = { { white_d65[0], white_d65[1], white_d65[2] } };
        double d, k, k4, rgb[3];
        int i;

        white = multiply(xyz_to_cam, white);
        v.c = 0.69;
        v.nc = 1;
        d = 1 - 1 / 3.6 * exp((-luminance - 42) / 92);
        k = 1 / (5 * luminance + 1);
        k4 = k * k * k * k;
        v.fl = k4 * luminance + 0.1 * (1 - k4) * (1 - k4) * cbrt(5 * luminance);
        v.n = y_from_tone(50) / 100;
        v.z = 1.48 + sqrt(v.n);
        v.nbb = 0.725 / pow(v.n, 0.2);
        for (i = 0; i < 3; ++i) {
                v.discount[i] = d * (100 / white.v[i]) + 1 - d;
                rgb[i] = adapt(v.fl * v.discount[i] * white.v[i] / 100);
        }
        v.aw = (2 * rgb[0] + rgb[1] + 0.05 * rgb[2]) * v.nbb;
        return v;
}

VulkUIHCT vulkui_hct_from_rgb(uint32_t rgb)
{
        const conditions view = get_view();
        VulkUIHCT o;
        vec3 linear = linear_from_rgb(rgb), cone;
        double c[3], a, b, u, p2, hue, shifted, j, t, alpha;
        int i;

        cone = multiply(xyz_to_cam, multiply(srgb_to_xyz, linear));
        for (i = 0; i < 3; ++i)
                c[i] = adapt(view.fl * view.discount[i] * cone.v[i] / 100);

        a = (11 * c[0] - 12 * c[1] + c[2]) / 11;
        b = (c[0] + c[1] - 2 * c[2]) / 9;
        u = (20 * c[0] + 20 * c[1] + 21 * c[2]) / 20;
        p2 = (40 * c[0] + 20 * c[1] + c[2]) / 20;
        hue = wrap(atan2(b, a) * 180 / M_PI);
        j = 100 * pow(p2 * view.nbb / view.aw, view.c * view.z);

        shifted = hue < 20.14 ? hue + 360 : hue;
        t = 50000.0 / 13 * 0.25 * (cos(shifted * M_PI / 180 + 2) + 3.8) *
            view.nc * view.nbb * hypot(a, b) / (u + 0.305);
        alpha = pow(1.64 - pow(0.29, view.n), 0.73) * pow(t, 0.9);

        o.hue = hue;
        o.chroma = alpha * sqrt(j / 100);
        o.tone = tone_from_y(multiply(srgb_to_xyz, linear).v[1]);
        return o;
}

/* ---- HCT to sRGB ---- */

/* Newton's method on the lightness; false if the color is not in sRGB */
static bool solve_exact(double hue, double chroma, double y, uint32_t *rgb)
{
        const conditions view = get_view();
        double inner = 1 / pow(1.64 - pow(0.29, view.n), 0.73);
        double p1 = 0.25 * (cos(hue + 2) + 3.8) * (50000.0 / 13) * view.nc *
                    view.nbb;
        double hsin = sin(hue), hcos = cos(hue), j = sqrt(y) * 11;
        int round;

        for (round = 0; round < 5; ++round) {
                double alpha = chroma == 0 || j == 0 ? 0 :
                                                       chroma / sqrt(j / 100);
                double t = pow(alpha * inner, 1 / 0.9);
                double p2 =
                        view.aw * pow(j / 100, 1 / view.c / view.z) / view.nbb;
                double gamma = 23 * (p2 + 0.305) * t /
                               (23 * p1 + 11 * t * hcos + 108 * t * hsin);
                double a = gamma * hcos, b = gamma * hsin, found;
                vec3 c = { {
                        unadapt((460 * p2 + 451 * a + 288 * b) / 1403),
                        unadapt((460 * p2 - 891 * a - 261 * b) / 1403),
                        unadapt((460 * p2 - 220 * a - 6300 * b) / 1403),
                } };

                c = multiply(linear_from_scaled, c);
                if (c.v[0] < 0 || c.v[1] < 0 || c.v[2] < 0)
                        return false;
                found = y_from_linear[0] * c.v[0] + y_from_linear[1] * c.v[1] +
                        y_from_linear[2] * c.v[2];
                if (found <= 0)
                        return false;
                if (round == 4 || fabs(found - y) < 0.002) {
                        *rgb = rgb_from_linear(c);
                        return c.v[0] <= 100.01 && c.v[1] <= 100.01 &&
                               c.v[2] <= 100.01;
                }
                j -= (found - y) * j / (2 * found);
        }
        return false;
}

/* The colors with the same Y form a polygon inside the RGB cube. When the
 * chroma is too high the answer is on its border, found by bisection. */

static double hue_of(vec3 linear)
{
        vec3 c = multiply(scaled_from_linear, linear);
        double r = adapt(c.v[0]), g = adapt(c.v[1]), b = adapt(c.v[2]);

        return atan2((r + g - 2 * b) / 9, (11 * r - 12 * g + b) / 11);
}

static bool in_cyclic_order(double a, double b, double c)
{
        return fmod(b - a + M_PI * 8, M_PI * 2) <
               fmod(c - a + M_PI * 8, M_PI * 2);
}

/* corner n (0-11) of the polygon: where it crosses that edge of the cube */
static bool polygon_corner(double y, int n, vec3 *corner)
{
        int free = n / 4, i = (free + 1) % 3, j = (free + 2) % 3;
        double a = n % 4 <= 1 ? 0 : 100, b = n % 2 == 0 ? 0 : 100;
        double x = (y - a * y_from_linear[i] - b * y_from_linear[j]) /
                   y_from_linear[free];

        corner->v[free] = x;
        corner->v[i] = a;
        corner->v[j] = b;
        return x >= 0 && x <= 100;
}

static void find_side(double y, double hue, vec3 *left, vec3 *right)
{
        double left_hue = 0, right_hue = 0;
        bool found = false, uncut = true;
        int n;

        for (n = 0; n < 12; ++n) {
                vec3 mid;
                double mid_hue;

                if (!polygon_corner(y, n, &mid))
                        continue;
                mid_hue = hue_of(mid);
                if (!found) {
                        *left = *right = mid;
                        left_hue = right_hue = mid_hue;
                        found = true;
                } else if (uncut ||
                           in_cyclic_order(left_hue, mid_hue, right_hue)) {
                        uncut = false;
                        if (in_cyclic_order(left_hue, hue, mid_hue)) {
                                *right = mid;
                                right_hue = mid_hue;
                        } else {
                                *left = mid;
                                left_hue = mid_hue;
                        }
                }
        }
}

static vec3 solve_border(double y, double hue)
{
        vec3 left = { { 0, 0, 0 } }, right = left;
        double left_hue;
        int axis, i, k;

        find_side(y, hue, &left, &right);
        left_hue = hue_of(left);
        for (axis = 0; axis < 3; ++axis) {
                bool up = left.v[axis] < right.v[axis];
                double l = delinearize(left.v[axis]) - 0.5;
                double r = delinearize(right.v[axis]) - 0.5;
                int lplane = (int)(up ? floor(l) : ceil(l));
                int rplane = (int)(up ? ceil(r) : floor(r));

                if (left.v[axis] == right.v[axis])
                        continue;
                for (i = 0; i < 8 && abs(rplane - lplane) > 1; ++i) {
                        int plane = (int)floor((lplane + rplane) / 2.0);
                        /* halfway between two 8-bit values */
                        double t = (linearize(plane + 0.5) - left.v[axis]) /
                                   (right.v[axis] - left.v[axis]);
                        double mid_hue;
                        vec3 mid;

                        for (k = 0; k < 3; ++k)
                                mid.v[k] = left.v[k] +
                                           (right.v[k] - left.v[k]) * t;
                        mid_hue = hue_of(mid);
                        if (in_cyclic_order(left_hue, hue, mid_hue)) {
                                right = mid;
                                rplane = plane;
                        } else {
                                left = mid;
                                left_hue = mid_hue;
                                lplane = plane;
                        }
                }
        }
        for (k = 0; k < 3; ++k)
                left.v[k] = (left.v[k] + right.v[k]) / 2;
        return left;
}

uint32_t vulkui_hct_to_rgb(double hue, double chroma, double tone)
{
        double y = y_from_tone(tone);
        uint32_t rgb;

        if (chroma < 0.0001 || tone < 0.0001 || tone > 99.9999) {
                vec3 gray = { { y, y, y } };

                return rgb_from_linear(gray);
        }
        hue = wrap(hue) / 180 * M_PI;
        if (solve_exact(hue, chroma, y, &rgb))
                return rgb;
        return rgb_from_linear(solve_border(y, hue));
}
