#version 450
// SPDX-License-Identifier: GPL-3.0-only
// must match VulkUIPush in src/gpu_frame.c
layout(push_constant) uniform PC {
        vec2 scale;
        vec2 clip_center; // of a clip with round corners
        vec2 clip_half;   // negative: there is none
        float time;       // seconds
        float backdrop;   // 0: tex is not what is behind the glass, there is none.
                          // Or how much of the light stays if that is light
        vec4 clip_radii;
        // only for GLASS, in pixels of the screen
        vec4 first, second; // center, half width and half height
        vec4 form;          // radius of each one, how much they melt, bevel
        vec4 optics;        // refraction, dispersion, blur, saturation
        vec4 light;         // shine, size and alpha of the shadow, tint
} pc;

layout(location = 0) in vec2 pos;    // pixels
layout(location = 1) in vec2 uv;     // atlas pixels, or offset from the center
layout(location = 2) in vec2 size;   // half width and half height
layout(location = 3) in vec4 radii;  // from the top left corner, clockwise
layout(location = 4) in vec4 params; // see src/internal.h
layout(location = 5) in vec4 color;
layout(location = 6) in uint mode;

layout(location = 0) out vec2 o_uv;
layout(location = 1) flat out vec2 o_size;
layout(location = 2) flat out vec4 o_radii;
layout(location = 3) flat out vec4 o_params;
layout(location = 4) out vec4 o_color;
layout(location = 5) flat out uint o_mode;

void main()
{
        gl_Position = vec4(pos * pc.scale - 1.0, 0.0, 1.0);
        o_uv = uv;
        o_size = size;
        o_radii = radii;
        o_params = params;
        o_color = color;
        o_mode = mode;
}
