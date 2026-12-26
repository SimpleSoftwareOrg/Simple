#ifndef APPS_CLUB_FACE_NIGHT_LEAD_SRC_NIGHT_LEAD_INTERNAL_H
#define APPS_CLUB_FACE_NIGHT_LEAD_SRC_NIGHT_LEAD_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/lead/lead.h"
#include "apps/club/face/night_lead/night_lead.h"

enum {
    NIGHT_LEAD_ROWS_MAX = 40,
    NIGHT_LEAD_DAY_MINUTES = 1440,
    NIGHT_LEAD_HOUR_MINUTES = 60,
    NIGHT_LEAD_TEN = 10,
    NIGHT_LEAD_END_BYTES = 8
};

enum {
    NIGHT_LEAD_PRIO_NONE = 0,
    NIGHT_LEAD_PRIO_EXTRA = 1,
    NIGHT_LEAD_PRIO_OVER = 2,
    NIGHT_LEAD_PRIO_BEFORE = 3,
    NIGHT_LEAD_PRIO_RUNNING = 4
};

typedef struct night_lead_count {
    uint32_t running;
    uint32_t night_events;
    uint32_t shown;
    uint32_t left;
    bool extra_running;
    uint8_t reserved[7];
} night_lead_count;

typedef struct night_lead_match {
    uint8_t index;
    bool found;
    bool is_running;
    bool is_over;
} night_lead_match;

typedef struct night_lead_shift_pick {
    uint8_t state;
    uint8_t event_index;
    uint8_t priority;
    bool has_row;
    bool cut_off;
    bool earlier_seen;
    uint8_t reserved[2];
    rows_place place;
} night_lead_shift_pick;

typedef struct night_lead_scratch {
    char name_digits[ROWS_DIGITS_BYTES];
    char time_digits[ROWS_DIGITS_BYTES];
    char end_text[NIGHT_LEAD_END_BYTES];
} night_lead_scratch;

typedef struct night_lead_reader_ctx {
    const night_lead_source *source;
    night_lead_scratch *scratch;
    uint32_t running_count;
    uint8_t reserved[4];
} night_lead_reader_ctx;

typedef struct night_lead_call_plan {
    const night_lead_source *source;
    const night_lead_cols *cols;
    night_lead_skip *skip;
    night_lead_count counts;
    night_lead_shift_pick pick;
    char work_digits[ROWS_DIGITS_BYTES];
    char shift_id_digits[ROWS_DIGITS_BYTES];
    rows *builder;
} night_lead_call_plan;

bool night_lead_text_bit(uint64_t mask, uint32_t index);
bool night_lead_text_parse_i64(core_str_t text, int64_t *value);
bool night_lead_text_open_events(const night_lead_source *source, rows_data *events);
bool night_lead_text_running_ok(const night_lead_source *source, rows_place place, int64_t *end_minutes);
size_t night_lead_text_clock(int64_t minutes, char output[NIGHT_LEAD_END_BYTES]);
void night_lead_text_split_to(core_str_t words, core_str_t *from, core_str_t *until);
void night_lead_text_parse_work(core_str_t work, lead_shift *shift);

void night_lead_build_count(const night_lead_source *source, night_lead_count *counts);
bool night_lead_build_read_event(const void *context, uint32_t target_index, lead_event *event);
void night_lead_build_pick_shift(const night_lead_source *source, const night_lead_count *counts,
                                 night_lead_shift_pick *pick);
bool night_lead_build_read_id(const night_lead_source *source, uint32_t target_index,
                              char digits[ROWS_DIGITS_BYTES], core_str_t *row_id);

typedef struct night_lead_bufs {
    char *name;
    char *first;
    char *second;
} night_lead_bufs;

void night_lead_call_emit_row(night_lead_call_plan *plan, const night_lead_bufs *bufs);
void night_lead_call_fill_skip(night_lead_call_plan *plan, uint8_t event_index);
bool night_lead_call_invoke(night_lead_call_plan *plan, night_lead_bufs *bufs);
bool night_lead_call_with_second(night_lead_call_plan *plan, night_lead_bufs *bufs);
bool night_lead_call_with_first(night_lead_call_plan *plan, night_lead_bufs *bufs);
bool night_lead_call_run(night_lead_call_plan *plan);

#endif
