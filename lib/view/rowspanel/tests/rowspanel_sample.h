#ifndef LIB_VIEW_ROWSPANEL_TESTS_ROWSPANEL_SAMPLE_H
#define LIB_VIEW_ROWSPANEL_TESTS_ROWSPANEL_SAMPLE_H

#include "lib/view/rowspanel/rowspanel.h"

enum { ROWSPANEL_SAMPLE_LISTS = 6, ROWSPANEL_SAMPLE_HEARD = 50520000 };

typedef struct rowspanel_sample {
    uint64_t now;
    rowspanel_form form;
    uint8_t reserved[4];
} rowspanel_sample;

extern const panels_row rowspanel_sample_rows[ROWSPANEL_SAMPLE_LISTS];

#endif
