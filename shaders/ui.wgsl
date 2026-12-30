// SPDX-License-Identifier: GPL-3.0-only
// The same as ui.vert and ui.frag, for WebGPU: change them together.

struct Push { // must match VulkUIPush in src/webgpu.c
        scale: vec2f,
        clip_center: vec2f, // of a clip with round corners
        clip_half: vec2f, // negative: there is none
        time: f32, // seconds
        unused: f32,
        clip_radii: vec4f,
}
@group(0) @binding(0) var<uniform> pc: Push;
@group(1) @binding(0) var tex: texture_2d<f32>; // the glyphs, or an image
@group(1) @binding(1) var smooth_sampler: sampler;

struct Vertex {
        @location(0) pos: vec2f, // pixels
        @location(1) uv: vec2f, // atlas pixels, or offset from the center
        @location(2) size: vec2f, // half width and half height
        @location(3) radii: vec4f, // from the top left corner, clockwise
        @location(4) params: vec4f, // see src/internal.h
        @location(5) color: vec4f,
        @location(6) mode: u32,
}
struct Pixel {
        @builtin(position) at: vec4f,
        @location(0) uv: vec2f,
        @location(1) @interpolate(flat, either) size: vec2f,
        @location(2) @interpolate(flat, either) radii: vec4f,
        @location(3) @interpolate(flat, either) params: vec4f,
        @location(4) color: vec4f,
        @location(5) @interpolate(flat, either) mode: u32,
}

@vertex fn draw_vertex(v: Vertex) -> Pixel {
        let p = v.pos * pc.scale - 1.0;

        // here y goes up
        return Pixel(vec4f(p.x, -p.y, 0.0, 1.0), v.uv, v.size, v.radii, v.params, v.color, v.mode);
}

// must match enum VulkUIMode in src/internal.h
const SHAPE = 0u;
const TEXT = 1u;
const SHADES = 2u;
const HUES = 3u;
const MESH = 4u;
const SHADOW = 5u;
const RIPPLE = 6u;
const IMAGE = 7u;
const ARC = 8u;

fn hue(h: f32) -> vec3f {
        return clamp(abs(fract(h + vec3f(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0) - 1.0, vec3f(0.0), vec3f(1.0));
}

// distance to the edge of a rounded rectangle; negative inside
fn box(p: vec2f, b: vec2f, r: vec4f) -> f32 {
        let side = select(r.xw, r.yz, p.x > 0.0);
        let k = select(side.x, side.y, p.y > 0.0);
        let q = abs(p) - b + k;

        return min(max(q.x, q.y), 0.0) + length(max(q, vec2f(0.0))) - k;
}

// distance to the line of an arc with round ends
fn arc(p: vec2f, r: f32, start: f32, sweep: f32) -> f32 {
        let h = sweep * 0.5;
        let m = start + h;
        let q = vec2f(cos(m) * p.x + sin(m) * p.y, abs(cos(m) * p.y - sin(m) * p.x));

        if (h >= 3.1415926 || atan2(q.y, q.x) <= h) {
                return abs(length(q) - r);
        }
        return distance(q, r * vec2f(cos(h), sin(h)));
}

// the light grain of the ripples of Android 12 and later
fn noise(p: vec2f) -> f32 {
        var n = fract(p * vec2f(5.3987, 5.4421));
        n += dot(n.yx, n.xy + vec2f(21.5351, 14.3137));
        let xy = n.x * n.y;
        return fract(xy * 95.4307) + fract(xy * 75.04961) - 1.0;
}

fn sparkles(p: vec2f, t: f32) -> f32 {
        let n = noise(p);
        var s = 0.0;

        for (var i = 0; i < 4; i++) {
                let l = f32(i) * 0.01;
                let d = 0.1 + 2.0 * l - n;
                var v = 0.0;

                if (d > 0.0) {
                        v = smoothstep(0.0, 1.0, l / d);
                }
                s += v * abs(sin(3.1415926 * v * (t + 0.55 * f32(i))));
        }
        return s;
}

fn circle(d: f32, r: f32) -> f32 {
        return 1.0 - smoothstep(0.5, 1.5, d / max(r, 0.001));
}

@fragment fn draw_pixel(in: Pixel) -> @location(0) vec4f {
        let uv = in.uv;
        let size = in.size;
        let radii = in.radii;
        let params = in.params;
        // only allowed out of the ifs
        let dx = dpdx(uv);
        let dy = dpdy(uv);
        var c = in.color.rgb;
        var a = 1.0;

        if (in.mode == TEXT) {
                a = textureSampleLevel(tex, smooth_sampler, uv / vec2f(textureDimensions(tex)), 0.0).r;
        } else if (in.mode == MESH) {
                a = clamp(uv.x, 0.0, 1.0);
        } else if (in.mode == ARC) {
                a = clamp(0.5 - arc(uv, radii.x, params.y, params.z) + params.x, 0.0, 1.0);
        } else if (in.mode == SHADOW) {
                // what Skia does: exp(-4 t^2), from the full shadow to nothing
                let t = clamp((box(uv, size, radii) + params.y) / (params.x + params.y), 0.0, 1.0);
                a = max(exp(-4.0 * t * t) - 0.018, 0.0);
        } else {
                let d = box(uv, size, radii);

                a = clamp(0.5 - d, 0.0, 1.0);
                if (in.mode == RIPPLE) {
                        let away = distance(uv, params.yz);
                        let wide = 0.115 * length(size);
                        let ring = circle(away, params.x + wide) - circle(away, max(params.x - wide, 0.0));
                        let grain = floor(in.at.xy / 2.0) * 0.0078125;

                        a *= circle(away, params.x);
                        if (params.w > 0.0) { // the grain is lighter than the wave
                                a += clamp(0.5 - d, 0.0, 1.0) * params.w * clamp(ring, 0.0, 1.0) *
                                     sparkles(grain, pc.time * 0.4);
                        }
                } else if (in.mode == IMAGE) {
                        let part = (params.zw - params.xy) / (2.0 * size);
                        let s = textureSampleGrad(tex, smooth_sampler,
                                                  mix(params.xy, params.zw, uv / (2.0 * size) + 0.5),
                                                  dx * part, dy * part);

                        c *= s.rgb;
                        a *= s.a;
                } else {
                        let t = clamp(uv / (2.0 * size) + 0.5, vec2f(0.0), vec2f(1.0));

                        if (params.x > 0.0) { // only the border
                                a *= clamp(d + params.x + 0.5, 0.0, 1.0);
                        }
                        if (in.mode == SHADES) {
                                c = mix(vec3f(1.0), c, t.x) * (1.0 - t.y);
                        } else if (in.mode == HUES) {
                                c = hue(clamp((uv.x + size.x - radii.x) / (2.0 * (size.x - radii.x)), 0.0, 1.0));
                        }
                }
        }
        if (pc.clip_half.x >= 0.0) {
                a *= clamp(0.5 - box(in.at.xy - pc.clip_center, pc.clip_half, pc.clip_radii), 0.0, 1.0);
        }
        return vec4f(c, in.color.a * a);
}
