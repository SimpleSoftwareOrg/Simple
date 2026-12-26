#ifndef APPS_CLUB_FACE_NIGHT_LEAD_NIGHT_LEAD_H
#define APPS_CLUB_FACE_NIGHT_LEAD_NIGHT_LEAD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"

enum {
    NIGHT_LEAD_STATE_NOT_ASKED = 0,
    NIGHT_LEAD_STATE_READ = 1,
    NIGHT_LEAD_STATE_FAILED = 2,
    NIGHT_LEAD_STATE_NOT_FOR_YOU = 3
};

typedef struct night_lead_source {
    const rows_data *cal_data;
    const rows_data *shift_data;
    const rows_data *running;
    const rows_table *event_table;
    rows_place cal_root;
    core_str_t cal_night;
    uint64_t cal_rest;
    uint64_t event_first_bits;
    uint64_t shift_first_bits;
    uint64_t shift_missing_bits;
    uint64_t shift_undated_bits;
    uint64_t shift_running_bits;
    uint64_t shift_orphan_bits;
    uint64_t shift_here_bits;
    uint8_t cal_state;
    uint8_t shift_state;
    uint8_t running_state;
    bool cal_has_night;
    uint8_t reserved[4];
} night_lead_source;

typedef struct night_lead_cols {
    uint16_t shape;
    uint8_t title_key;
    uint8_t first_key;
    uint8_t second_key;
    uint8_t reserved[3];
} night_lead_cols;

typedef struct night_lead_skip {
    char event_id_buf[ROWS_DIGITS_BYTES];
    char shift_id_buf[ROWS_DIGITS_BYTES];
    core_str_t event_id;
    core_str_t shift_id;
    bool active;
    bool has_event;
    bool event_running;
    bool has_shift;
    bool omit_calm;
    uint8_t reserved[3];
} night_lead_skip;

bool night_lead_emit(rows *builder, const night_lead_source *source, const night_lead_cols *cols,
                     night_lead_skip *skip);
bool night_lead_is_calm_same(core_str_t text);

#endif
