#pragma once
#include <stdint.h>
/* Rows covered by opaque, fully known GS block fills at both edges.
 * The packed scanout contains only the remaining rows, in order. */
typedef struct {
    unsigned top,bottom;
    uint32_t top_rgbx,bottom_rgbx;
} g3_gs_bands;
