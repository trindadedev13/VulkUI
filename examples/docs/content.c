/* SPDX-License-Identifier: GPL-3.0-only */
#include "docs.h"

#include "content.h" /* these two are written by content.py */
#include "data.h"

#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))

const int docs_block_count = COUNT(docs_blocks);
const int docs_section_count = COUNT(docs_sections);
const int docs_place_count = COUNT(docs_places);
const int docs_entry_count = COUNT(docs_entries);
const int docs_icon_count = COUNT(docs_icons);
const size_t docs_mono_size = sizeof docs_mono;
