#ifndef APPS_CLUB_FACE_NIGHT_SRC_NIGHT_INTERNAL_H
#define APPS_CLUB_FACE_NIGHT_SRC_NIGHT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/night/night.h"
#include "lib/base/core/str.h"

enum {
    NIGHT_SHAPE_NIGHT = 1,
    NIGHT_SHAPE_TROUBLE = 2,
    NIGHT_SHAPE_LEAD = 3,
    NIGHT_SHAPE_CANCELLED = 4,
    NIGHT_SHAPE_EVENT = 5,
    NIGHT_SHAPE_TICKET = 6,
    NIGHT_SHAPE_MINE = 7
};

enum {
    NIGHT_KEY_ROW = 1,
    NIGHT_KEY_NIGHT_DAY = 2,
    NIGHT_KEY_EVENTS = 3,
    NIGHT_KEY_LEFT_OUT = 4,
    NIGHT_KEY_NEXT_TITLE = 5,
    NIGHT_KEY_NEXT_DAY = 6,
    NIGHT_KEY_NEXT_IN_DAYS = 7,
    NIGHT_KEY_TO_NEXT = 8,
    NIGHT_KEY_EARLIER = 9,
    NIGHT_KEY_LATER = 10,
    NIGHT_KEY_TO_EARLIER = 11,
    NIGHT_KEY_TO_LATER = 12,
    NIGHT_KEY_WHY = 13,
    NIGHT_KEY_TITLE = 14,
    NIGHT_KEY_WHAT = 15,
    NIGHT_KEY_START_AT = 16,
    NIGHT_KEY_END_AT = 17,
    NIGHT_KEY_TO_NIGHT = 18,
    NIGHT_KEY_FROM_BEFORE = 19,
    NIGHT_KEY_BEGUN = 20,
    NIGHT_KEY_WAIT_HOURS = 21,
    NIGHT_KEY_WAIT_MINUTES = 22,
    NIGHT_KEY_WAIT_DAYS = 23,
    NIGHT_KEY_MORE = 24,
    NIGHT_KEY_OVER = 25,
    NIGHT_KEY_CANCELLED = 26,
    NIGHT_KEY_MY_STATE = 27,
    NIGHT_KEY_POSITION = 28,
    NIGHT_KEY_POSITION_NUMBER = 29,
    NIGHT_KEY_MY_START_AT = 30,
    NIGHT_KEY_MY_END_AT = 31,
    NIGHT_KEY_MY_EVENT = 32,
    NIGHT_KEY_STATE = 33,
    NIGHT_KEY_FIRST = 34,
    NIGHT_KEY_LEADS = 35,
    NIGHT_KEY_KIND = 36,
    NIGHT_KEY_SERIES = 37,
    NIGHT_KEY_LINE_UP = 38,
    NIGHT_KEY_LINE_UP_MORE = 39,
    NIGHT_KEY_ABOUT = 40,
    NIGHT_KEY_DRESS = 41,
    NIGHT_KEY_NUMBER = 42,
    NIGHT_KEY_PRICE = 43,
    NIGHT_KEY_FOR_TWO = 44,
    NIGHT_KEY_OVERLAP = 45,
    NIGHT_KEY_OVERLAP_TITLE = 46,
    NIGHT_KEY_OVERLAP_START_AT = 47,
    NIGHT_KEY_OVERLAP_END_AT = 48,
    NIGHT_KEY_OTHER_YEAR = 49,
    NIGHT_KEY_NEXT_OTHER_YEAR = 50
};

enum {
    NIGHT_EVENT_ROWS_MAX = 40,
    NIGHT_SHIFT_ROWS_MAX = 40,
    NIGHT_TICKET_ROWS_MAX = 40,
    NIGHT_CANCELLED_MAX = 3,
    NIGHT_LINK_BYTES = 24,
    NIGHT_TROUBLE_BYTES = 24
};

typedef struct night_slot {
    const rows_data *data;
    rows_place place;
} night_slot;

typedef struct night_cell_ask {
    const rows_data *data;
    rows_place place;
    core_str_t name;
    char *digits;
} night_cell_ask;

typedef core_str_t (*night_text_fn)(void *state, const night_cell_ask *ask);

typedef struct night_probe {
    night_text_fn read_text;
    void *state;
} night_probe;

typedef struct night_target {
    unsigned char *place;
    uint32_t capacity;
    uint8_t reserved[4];
    uint32_t *bytes;
} night_target;

typedef struct night_ctx {
    rows_data root_data;
    rows_data events;
    rows_data shifts;
    const rows_data *running;
    rows_place root;
    int64_t night;
    int64_t now_utc;
    uint64_t rest;
    uint64_t event_first_bits;
    uint64_t shift_first_bits;
    uint64_t shift_missing_bits;
    uint64_t shift_undated_bits;
    uint64_t shift_running_bits;
    uint64_t shift_orphan_bits;
    uint64_t shift_here_bits;
    const night_probe *probe;
    uint8_t calendar_state;
    uint8_t shifts_state;
    uint8_t running_state;
    bool one_night;
    bool has_night;
    uint8_t reserved[3];
} night_ctx;

enum {
    NIGHT_LEAD_EVENTS_MAX = 8,
    NIGHT_LEAD_NONE = UINT8_MAX
};

typedef enum {
    NIGHT_PRIO_NONE = 0,
    NIGHT_PRIO_EXTRA = 1,
    NIGHT_PRIO_OVER = 2,
    NIGHT_PRIO_BEFORE = 3,
    NIGHT_PRIO_RUNNING = 4
} night_prio;

typedef struct night_lead_slot {
    rows_place place;
    bool is_running;
    bool is_over;
    bool is_off;
    uint8_t reserved;
} night_lead_slot;

typedef struct night_lead {
    night_lead_slot slots[NIGHT_LEAD_EVENTS_MAX];
    rows_place shift_place;
    rows_place cancelled_place;
    uint32_t shown;
    uint32_t more;
    uint32_t over;
    uint32_t leading;
    uint32_t shift_slot;
    night_prio shift_prio;
    bool shift_unknown;
    bool extra_running;
    bool shift_off;
    bool earlier_seen;
    bool has_cancelled;
    bool has_next;
    uint8_t reserved[2];
} night_lead;

extern const rows_table night_from_event;
extern const rows_table night_from_ticket;

__attribute__((warn_unused_result)) core_str_t night_read_cell(const night_ctx *ctx, night_slot slot, const char *name, char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool night_read_number(const night_ctx *ctx, night_slot slot, const char *name, int64_t *number);
__attribute__((warn_unused_result)) bool night_read_is(const night_ctx *ctx, night_slot slot, const char *name, const char *word);
__attribute__((warn_unused_result)) bool night_read_open(const night_ctx *ctx, night_slot slot);
__attribute__((warn_unused_result)) bool night_read_takes_place(const night_ctx *ctx, night_slot slot);
__attribute__((warn_unused_result)) bool night_read_runs_from_before(const night_ctx *ctx, night_slot slot);

__attribute__((warn_unused_result)) bool night_bit(uint64_t mask, uint32_t index);
__attribute__((warn_unused_result)) uint64_t night_with_bit(uint64_t mask, uint32_t index);
__attribute__((warn_unused_result)) bool night_join_probed(const night_ask *ask, const night_target *target, const night_probe *probe);

void night_choose(const night_ctx *ctx, night_lead *lead);
__attribute__((warn_unused_result)) night_slot night_lead_event(const night_ctx *ctx, const night_lead *lead, uint32_t index);

typedef struct night_copy {
    const char *name;
    uint8_t key;
    bool number;
    uint8_t reserved[6];
} night_copy;

typedef struct night_cells {
    const night_copy *cells;
    uint32_t count;
    uint8_t reserved[4];
} night_cells;

void night_put_cells(rows *builder, const night_ctx *ctx, night_slot slot, const night_cells *all);
void night_put_night_link(rows *builder, uint8_t key, int64_t night);
void night_put_day(rows *builder, const night_ctx *ctx, int64_t night);
__attribute__((warn_unused_result)) bool night_other_year(const night_ctx *ctx, int64_t day);
void night_put_switch(rows *builder, uint8_t key, bool holds);
void night_put_word(rows *builder, uint8_t key, const char *word);

void night_lead_put(rows *builder, const night_ctx *ctx, const night_lead *lead);
void night_events_put(rows *builder, const night_ctx *ctx, const night_lead *lead);
void night_troubles_put(rows *builder, const night_ctx *ctx);

#endif
