#version 450
// SPDX-License-Identifier: GPL-3.0-only
layout(set = 0, binding = 0) uniform sampler2D tex; // the glyphs, or an image

layout(push_constant) uniform PC {
        vec2 scale;
        vec2 clip_center;
        vec2 clip_half;
        float time;
        float unused;
        vec4 clip_radii;
} pc;

layout(location = 0) in vec2 uv;
layout(location = 1) flat in vec2 size;
layout(location = 2) flat in vec4 radii;
layout(location = 3) flat in vec4 params;
layout(location = 4) in vec4 color;
layout(location = 5) flat in uint mode;

layout(location = 0) out vec4 o;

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

void main()
{
        vec3 c = color.rgb;
        float a = 1.0;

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
                float d = box(uv, size, radii);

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
        if (pc.clip_half.x >= 0.0)
                a *= clamp(0.5 - box(gl_FragCoord.xy - pc.clip_center, pc.clip_half, pc.clip_radii), 0.0, 1.0);
        o = vec4(c, color.a * a);
}
