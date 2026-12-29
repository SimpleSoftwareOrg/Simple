#ifndef APPS_CLUB_FACE_MONTH_MONTH_H
#define APPS_CLUB_FACE_MONTH_MONTH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum { MONTH_NOT_ASKED = 0, MONTH_READ = 1, MONTH_FAILED = 2, MONTH_NOT_FOR_YOU = 3 };

typedef struct month_ask {
    const rows_data *coming;
    const rows_data *past;
    const rows_data *due;
    int64_t now_utc;
    uint8_t coming_state;
    uint8_t past_state;
    uint8_t due_state;
    bool coming_cut;
    bool past_cut;
    uint8_t reserved[3];
} month_ask;

extern const rows_table month_table;

void month_fill(rows *builder, const month_ask *ask);
__attribute__((warn_unused_result)) bool month_join(const month_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
