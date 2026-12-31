/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ADAPTIVE_FORM_H
#define ADAPTIVE_FORM_H

#include <vulkui/adaptive.h>

/* everything that the program remembers */
typedef struct Form {
        int look; /* a VulkUILook */
        int plan;
        bool backup, sheet, dialog;
        float quality;
        char name[64];
        int saved; /* times */
        bool erased;
} Form;

void form_draw(Form *, VulkUI *);

#endif
