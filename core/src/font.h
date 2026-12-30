/* SPDX-License-Identifier: GPL-3.0-only */
/* Font files: outlines, sizes and weights. Only for text.c. */
#ifndef VULKUI_FONT_H
#define VULKUI_FONT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct VulkUIFace VulkUIFace;

/* size of one pixel: 1 byte. x and y: from the origin of the letter to the top
 * left corner of the picture. */
typedef struct VulkUIBitmap {
        uint8_t *pixels; /* NULL: there is nothing to see */
        int width, height, x, y;
} VulkUIBitmap;

/* copies the file; NULL if it is not usable */
VulkUIFace *vulkui_face_open(const void *data, size_t size);
void vulkui_face_close(VulkUIFace *);
/* it can make weights other than its own */
bool vulkui_face_is_variable(const VulkUIFace *);
/* 0: it does not have it */
int vulkui_face_glyph(const VulkUIFace *, uint32_t code_point);
int vulkui_face_glyph_count(const VulkUIFace *);
/* These two are for a size of 1. weight is only for variable fonts; 0 is the
 * one of the file. */
float vulkui_face_advance(const VulkUIFace *, int glyph, int weight);
float vulkui_face_kern(const VulkUIFace *, int first, int second);
/* from the baseline, both positive, for a size of 1 */
void vulkui_face_metrics(const VulkUIFace *, float *ascent, float *descent);
/* size: pixels; shift: part of a pixel, to the right. Free the pixels. */
bool vulkui_face_draw(const VulkUIFace *, int glyph, int weight, float size,
                      float shift, VulkUIBitmap *);

#endif
