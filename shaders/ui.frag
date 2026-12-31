#version 450
// SPDX-License-Identifier: GPL-3.0-only
layout(set = 0, binding = 0) uniform sampler2D tex; // the glyphs, or an image

layout(push_constant) uniform PC {
        vec2 scale;
        vec2 clip_center;
        vec2 clip_half;
        float time;
        float backdrop;
        vec4 clip_radii;
        // only for GLASS, in pixels of the screen
        vec4 first, second;
        vec4 form;
        vec4 optics;
        vec4 light;
} pc;

layout(location = 0) in vec2 uv;
layout(location = 1) flat in vec2 size;
layout(location = 2) flat in vec4 radii;
layout(location = 3) flat in vec4 params;
layout(location = 4) in vec4 color;
layout(location = 5) flat in uint mode;

layout(location = 0) out vec4 o;

// Built twice: with ONLY_GLASS it is what draws the glasses, that is heavier.

// must match enum VulkUIMode in src/internal.h
const uint SHAPE = 0u, TEXT = 1u, SHADES = 2u, HUES = 3u, MESH = 4u,
           SHADOW = 5u, RIPPLE = 6u, IMAGE = 7u, ARC = 8u;

vec3 hue(float h)
{
        return clamp(abs(fract(h + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
}

// distance to the edge of a rounded rectangle; negative inside
float box(vec2 p, vec2 b, vec4 r)
{
        vec2 side = p.x > 0.0 ? r.yz : r.xw;
        float k = p.y > 0.0 ? side.y : side.x;
        vec2 q = abs(p) - b + k;

        return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - k;
}

// the same with the corners of iOS, that are not circles
float smooth_box(vec2 p, vec2 b, vec4 r, float n)
{
        vec2 side = p.x > 0.0 ? r.yz : r.xw;
        float k = p.y > 0.0 ? side.y : side.x;
        vec2 q = abs(p) - b + k;

        if (min(q.x, q.y) <= 0.0)
                return max(q.x, q.y) - k;
        return pow(pow(q.x, n) + pow(q.y, n), 1.0 / n) - k;
}

// distance to the line of an arc with round ends
float arc(vec2 p, float r, float start, float sweep)
{
        float h = sweep * 0.5, m = start + h;
        vec2 q = vec2(cos(m) * p.x + sin(m) * p.y, abs(cos(m) * p.y - sin(m) * p.x));

        if (h >= 3.1415926 || atan(q.y, q.x) <= h)
                return abs(length(q) - r);
        return distance(q, r * vec2(cos(h), sin(h)));
}

// the light grain of the ripples of Android 12 and later
float noise(vec2 n)
{
        n = fract(n * vec2(5.3987, 5.4421));
        n += dot(n.yx, n.xy + vec2(21.5351, 14.3137));
        float xy = n.x * n.y;
        return fract(xy * 95.4307) + fract(xy * 75.04961) - 1.0;
}

float sparkles(vec2 p, float t)
{
        float n = noise(p), s = 0.0;

        for (int i = 0; i < 4; ++i) {
                float l = float(i) * 0.01, d = 0.1 + 2.0 * l - n;
                float v = d > 0.0 ? smoothstep(0.0, 1.0, l / d) : 0.0;

                s += v * abs(sin(3.1415926 * v * (t + 0.55 * float(i))));
        }
        return s;
}

float circle(float d, float r)
{
        return 1.0 - smoothstep(0.5, 1.5, d / max(r, 0.001));
}

#ifdef ONLY_GLASS
// ---- glass ----

// distance to the one or two shapes, that melt when they are near
float glass(vec2 p)
{
        float a = box(p - pc.first.xy, pc.first.zw, pc.form.xxxx), b, h;

        if (pc.second.z <= 0.0)
                return a;
        b = box(p - pc.second.xy, pc.second.zw, pc.form.yyyy);
        h = max(pc.form.z - abs(a - b), 0.0) / max(pc.form.z, 0.001);
        return min(a, b) - h * h * pc.form.z * 0.25;
}

// what is behind a point; the smaller versions of it are already a bit blurred
vec4 behind(vec2 p, float spread, float level)
{
        vec2 whole = vec2(textureSize(tex, 0));
        vec4 sum = vec4(0.0);

        if (spread < 0.5)
                return textureLod(tex, p / whole, level);
        for (int i = 0; i < 16; ++i) { // a spiral
                float turn = float(i) * 2.3999632, r = sqrt((float(i) + 0.5) / 16.0) * spread;
                sum += textureLod(tex, (p + r * vec2(cos(turn), sin(turn))) / whole, level);
        }
        return sum / 16.0;
}

// how light everything behind the first shape is, the same for all of its pixels
float light_behind()
{
        vec2 whole = vec2(textureSize(tex, 0));
        vec3 sum = vec3(0.0);

        for (int i = 0; i < 8; ++i) {
                vec2 at = vec2((float(i) + 0.5) / 4.0 - 1.0, i % 2 == 0 ? -0.4 : 0.4);
                sum += textureLod(tex, (pc.first.xy + at * pc.first.zw) / whole, 4.0).rgb;
        }
        return dot(sum / 8.0, vec3(0.2126, 0.7152, 0.0722));
}

vec4 draw_glass(vec2 p, vec4 tint)
{
        float d = glass(p), bevel = max(pc.form.w, 1.0), cover = clamp(0.5 - d, 0.0, 1.0);
        float shadow = 0.0;

        if (pc.light.y > 0.0) {
                float s = clamp((glass(p - vec2(0.0, pc.light.y * 0.25)) + pc.light.y * 0.5) /
                                        (pc.light.y * 1.5), 0.0, 1.0);
                shadow = pc.light.z * max(exp(-4.0 * s * s) - 0.018, 0.0) * (1.0 - cover);
        }
        if (cover <= 0.0)
                return vec4(0.0, 0.0, 0.0, shadow * tint.a);

        // which way the edge is, and how far it goes in: 1 at the edge
        vec2 side = vec2(glass(p + vec2(1.0, 0.0)) - glass(p - vec2(1.0, 0.0)),
                         glass(p + vec2(0.0, 1.0)) - glass(p - vec2(0.0, 1.0)));
        side /= max(length(side), 0.001);
        float edge = clamp(1.0 + d / bevel, 0.0, 1.0);
        float bend = 1.0 - sqrt(max(1.0 - edge * edge, 0.0)); // as the side of a drop
        vec3 c = tint.rgb;

        if (pc.backdrop > 0.0) {
                // the side is thinner, and what it bends can almost be read
                float spread = pc.optics.z * (1.0 - 0.7 * edge), level = max(log2(max(spread, 1.0)) - 1.0, 0.0);
                vec2 moved = -side * bend * pc.optics.x, apart = moved * pc.optics.y;

                vec4 s = behind(p + moved, spread, level);

                if (dot(apart, apart) > 0.25) { // each color bends a bit more than another
                        s.r = behind(p + moved - apart, spread, level).r;
                        s.b = behind(p + moved + apart, spread, level).b;
                }
                c = s.rgb / max(s.a, 0.001); // of a window that may be transparent
                c = clamp(mix(vec3(dot(c, vec3(0.2126, 0.7152, 0.0722))), c, pc.optics.w), 0.0, 1.0);
                float all = mix(s.a, 1.0, pc.light.w);
                c = mix(c * s.a, tint.rgb, pc.light.w) / max(all, 0.001);
                if (pc.backdrop < 1.0)
                        c *= mix(1.0, pc.backdrop, smoothstep(0.2, 0.6, light_behind()));
                cover *= all;
        } else {
                cover *= mix(pc.light.w, 1.0, 0.7); // without it, a plain one
        }

        // the light comes from the top left, and leaves through the other side
        float facing = dot(side, normalize(vec2(-0.6, -0.8)));
        float wide = max(1.0, bevel * 0.06);
        float rim = clamp(1.0 + d / wide, 0.0, 1.0) * (0.25 + 0.75 * facing * facing);
        float glow = edge * edge * edge * max(abs(facing) - 0.3, 0.0) * 0.2;

        c = mix(c, vec3(1.0), clamp((rim + glow) * pc.light.x, 0.0, 1.0));
        float a = cover + shadow;
        return vec4(c * cover / a, a * tint.a);
}

#endif

void main()
{
        vec3 c = color.rgb;
        float a = 1.0;

#ifdef ONLY_GLASS
        vec4 g = draw_glass(gl_FragCoord.xy, color);

        c = g.rgb;
        a = color.a > 0.0 ? g.a / color.a : 0.0;
#else
        if (mode == TEXT) {
                a = texture(tex, uv / vec2(textureSize(tex, 0))).r;
        } else if (mode == MESH) {
                a = clamp(uv.x, 0.0, 1.0);
        } else if (mode == ARC) {
                a = clamp(0.5 - arc(uv, radii.x, params.y, params.z) + params.x, 0.0, 1.0);
        } else if (mode == SHADOW) {
                // what Skia does: exp(-4 t^2), from the full shadow to nothing
                float t = clamp((box(uv, size, radii) + params.y) / (params.x + params.y), 0.0, 1.0);
                a = max(exp(-4.0 * t * t) - 0.018, 0.0);
        } else {
                float d = mode == SHAPE && params.y > 0.0 ?
                                  smooth_box(uv, size, radii, params.y) : box(uv, size, radii);

                a = clamp(0.5 - d, 0.0, 1.0);
                if (mode == RIPPLE) {
                        float from = distance(uv, params.yz), wide = 0.115 * length(size);
                        float ring = circle(from, params.x + wide) - circle(from, max(params.x - wide, 0.0));
                        vec2 grain = floor(gl_FragCoord.xy / 2.0) * 0.0078125;

                        a *= circle(from, params.x);
                        if (params.w > 0.0) // the grain is lighter than the wave
                                a += clamp(0.5 - d, 0.0, 1.0) * params.w * clamp(ring, 0.0, 1.0) *
                                     sparkles(grain, pc.time * 0.4);
                } else if (mode == IMAGE) {
                        vec4 s = texture(tex, mix(params.xy, params.zw, uv / (2.0 * size) + 0.5));

                        c *= s.rgb;
                        a *= s.a;
                } else {
                        vec2 t = clamp(uv / (2.0 * size) + 0.5, 0.0, 1.0);

                        if (params.x > 0.0) // only the border
                                a *= clamp(d + params.x + 0.5, 0.0, 1.0);
                        if (mode == SHADES)
                                c = mix(vec3(1.0), c, t.x) * (1.0 - t.y);
                        else if (mode == HUES)
                                c = hue(clamp((uv.x + size.x - radii.x) / (2.0 * (size.x - radii.x)), 0.0, 1.0));
                }
        }
#endif
        if (pc.clip_half.x >= 0.0)
                a *= clamp(0.5 - box(gl_FragCoord.xy - pc.clip_center, pc.clip_half, pc.clip_radii), 0.0, 1.0);
        o = vec4(c, color.a * a);
}
