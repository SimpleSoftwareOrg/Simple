#ifndef APPS_CLUB_FACE_NIGHT_SRC_NIGHT_INTERNAL_H
#define APPS_CLUB_FACE_NIGHT_SRC_NIGHT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/night/night.h"
#include "lib/base/core/str.h"

enum {
    NIGHT_SHAPE_NIGHT = 1,
    NIGHT_SHAPE_CALM = 2,
    NIGHT_SHAPE_TROUBLE = 3,
    NIGHT_SHAPE_BEFORE = 4,
    NIGHT_SHAPE_EVENT = 5,
    NIGHT_SHAPE_TICKET = 6,
    NIGHT_SHAPE_NOTE = 7,
    NIGHT_SHAPE_STATE = 8,
    NIGHT_SHAPE_MINE = 9,
    NIGHT_SHAPE_MINE_NOTE = 10,
    NIGHT_SHAPE_WAY = 11,
    NIGHT_SHAPE_BEFORE_MINE = 12,
    NIGHT_SHAPE_LEAD = 13,
    NIGHT_SHAPE_BEFORE_HEAD = 14,
    NIGHT_SHAPE_BEFORE_LINE_UP = 15,
    NIGHT_SHAPE_EVENT_HEAD = 16,
    NIGHT_SHAPE_FACT = 17,
    NIGHT_SHAPE_LINE_UP_MISS = 18,
    NIGHT_SHAPE_BEGINNING = 19,
    NIGHT_SHAPE_LEAD_OPEN = 20,
    NIGHT_SHAPE_LEAD_LINE = 21,
};

enum {
    NIGHT_KEY_ROW = 1,
    NIGHT_KEY_NIGHT = 2,
    NIGHT_KEY_DAY_WORDS = 3,
    NIGHT_KEY_COUNT = 4,
    NIGHT_KEY_EARLIER = 5,
    NIGHT_KEY_LATER = 6,
    NIGHT_KEY_EARLIER_WORDS = 7,
    NIGHT_KEY_LATER_WORDS = 8,
    NIGHT_KEY_TEXT = 9,
    NIGHT_KEY_TITLE = 10,
    NIGHT_KEY_TIME_WORDS = 11,
    NIGHT_KEY_LINE_UP = 12,
    NIGHT_KEY_BEGINNING = 13,
    NIGHT_KEY_DRESS = 14,
    NIGHT_KEY_LINK = 15,
    NIGHT_KEY_NAME = 16,
    NIGHT_KEY_PRICE_WORDS = 17,
    NIGHT_KEY_FIRST = 18,
    NIGHT_KEY_SECOND = 19,
    NIGHT_KEY_WHEN = 20,
    NIGHT_KEY_OPENS = 21,
    NIGHT_KEY_LABEL = 22
};

enum {
    NIGHT_JOINED_BYTES = 384,
    NIGHT_CANCELLED_LINES_MAX = 3,
    NIGHT_STATE_WORD_BYTES = 64,
    NIGHT_TROUBLE_ID_BYTES = 32,
    NIGHT_SHIFT_ROWS_MAX = 40,
    NIGHT_EVENT_ROWS_MAX = 40,
    NIGHT_OTHER_ROWS_MAX = 40,
    NIGHT_UTF8_CONT_MASK = 0xC0,
    NIGHT_UTF8_CONT_BITS = 0x80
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

typedef struct night_shift_meta {
    char id_digits[ROWS_DIGITS_BYTES];
    char event_digits[ROWS_DIGITS_BYTES];
    char night_digits[ROWS_DIGITS_BYTES];
    core_str_t row_id;
    core_str_t event;
    core_str_t night;
    bool has_night;
    bool is_gone;
    bool valid;
    uint8_t reserved[5];
} night_shift_meta;

typedef struct night_ctx {
    rows_data cal_data;
    rows_data shift_data;
    const rows_data *running;
    rows_place cal_root;
    char cal_night_digits[ROWS_DIGITS_BYTES];
    core_str_t cal_night;
    int64_t now_utc;
    int64_t lead_now_utc;
    uint64_t cal_rest;
    uint64_t event_first_bits;
    uint64_t shift_first_bits;
    uint64_t shift_missing_bits;
    uint64_t shift_undated_bits;
    uint64_t shift_running_bits;
    uint64_t shift_orphan_bits;
    uint64_t shift_here_bits;
    const night_probe *probe;
    uint8_t cal_state;
    uint8_t shift_state;
    uint8_t running_state;
    bool one_night;
    bool cal_has_night;
    bool has_now;
    bool has_lead_now;
    uint8_t reserved;
} night_ctx;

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
    bool omit_next;
    bool omit_said;
    bool omit_full_calm;
} night_lead_skip;

typedef struct night_view {
    const night_ctx *ctx;
    const night_lead_skip *lead;
} night_view;

extern const rows_table night_cal_root_table;
extern const rows_table night_cal_calm_table;
extern const rows_table night_cal_event_table;
extern const rows_table night_cal_ticket_table;
extern const rows_table night_cal_note_table;
extern const rows_table night_shift_table;
extern const rows_table night_shift_note_table;

__attribute__((warn_unused_result)) core_str_t night_read_cell(const night_ctx *ctx, night_slot slot, const char *name,
                                                               char digits[ROWS_DIGITS_BYTES]);
__attribute__((warn_unused_result)) bool night_read_parse_i64(core_str_t text, int64_t *out);
__attribute__((warn_unused_result)) bool night_read_parse_range(core_str_t text, int32_t low, int32_t high, int32_t *out);
__attribute__((warn_unused_result)) bool night_read_start_utc(const night_ctx *ctx, night_slot slot, int32_t shown_night, int64_t *out);
__attribute__((warn_unused_result)) bool night_read_shift_meta(const night_ctx *ctx, night_slot slot, night_shift_meta *out);
__attribute__((warn_unused_result)) bool night_read_takes_place(const night_ctx *ctx, night_slot slot);
__attribute__((warn_unused_result)) bool night_read_event_is_over(const night_ctx *ctx, night_slot slot);
__attribute__((warn_unused_result)) size_t night_read_utf8_cut(core_str_t body, size_t room);
void night_read_put_signed(rows *builder, uint8_t key, core_str_t text);
void night_read_put_prefix_masked(rows *builder, uint8_t key, core_str_t prefix, core_str_t body);
void night_read_put_suffix_cut(rows *builder, uint8_t key, core_str_t body, core_str_t suffix);

__attribute__((warn_unused_result)) bool night_join_bit(uint64_t mask, uint32_t index);
__attribute__((warn_unused_result)) uint64_t night_join_with_bit(uint64_t mask, uint32_t index);
__attribute__((warn_unused_result)) bool night_join_open_inner(night_slot parent, const rows_table *table, rows_data *inner);
__attribute__((warn_unused_result)) bool night_join_shift_other_day(const night_ctx *ctx, const night_shift_meta *shift);
__attribute__((warn_unused_result)) bool night_join_other_seen(const night_ctx *ctx, uint32_t limit_index, core_str_t title);
__attribute__((warn_unused_result)) bool night_join_probed(const night_ask *ask, const night_target *target, const night_probe *probe);

enum {
    NIGHT_LEAD_EVENTS_MAX = 8,
    NIGHT_LEAD_NONE = UINT8_MAX,
    NIGHT_LEAD_DAY_MINUTES = 1440,
    NIGHT_LEAD_HOUR_MINUTES = 60,
    NIGHT_LEAD_TEN = 10,
    NIGHT_LEAD_END_BYTES = 8,
    NIGHT_LEAD_DAY_BYTES = 32,
    NIGHT_LEAD_PRIO_NONE = 0,
    NIGHT_LEAD_PRIO_EXTRA = 1,
    NIGHT_LEAD_PRIO_OVER = 2,
    NIGHT_LEAD_PRIO_BEFORE = 3,
    NIGHT_LEAD_PRIO_RUNNING = 4
};

typedef struct night_lead_slot {
    rows_place place;
    bool is_running;
    bool is_over;
    bool is_off;
    uint8_t reserved;
} night_lead_slot;

typedef struct night_lead_state {
    night_lead_slot slots[NIGHT_LEAD_EVENTS_MAX];
    rows_data events;
    rows_place shift_place;
    rows_place next_place;
    rows_place cancel_place;
    core_str_t want_next_name;
    core_str_t want_next_day;
    int64_t next_night;
    uint32_t shown;
    uint32_t more;
    uint32_t over;
    uint32_t lead_index;
    uint32_t shift_event;
    uint8_t shift_state;
    uint8_t shift_prio;
    bool extra_running;
    bool shift_cut_off;
    bool earlier_seen;
    bool shift_has_row;
    bool shift_off;
    bool want_next;
    bool has_next_row;
    bool has_cancelled;
    uint8_t reserved[4];
} night_lead_state;

typedef struct night_lead_bufs {
    char name_digits[ROWS_DIGITS_BYTES];
    char time_digits[ROWS_DIGITS_BYTES];
    char work_digits[ROWS_DIGITS_BYTES];
    char other_digits[ROWS_DIGITS_BYTES];
    char cancel_digits[ROWS_DIGITS_BYTES];
    char day_text[NIGHT_LEAD_DAY_BYTES];
    char end_text[NIGHT_LEAD_END_BYTES];
} night_lead_bufs;

struct lead_facts;
struct lead_shift;
__attribute__((warn_unused_result)) size_t night_lead_long_day(const night_ctx *ctx, int64_t day, char place[32]);
__attribute__((warn_unused_result)) core_str_t night_lead_strip_since(core_str_t text);
__attribute__((warn_unused_result)) bool night_lead_next_day_eq(int64_t day, core_str_t wanted);
__attribute__((warn_unused_result)) bool night_lead_is_calm_same(core_str_t text);
__attribute__((warn_unused_result)) bool night_lead_parse_calm(core_str_t text, core_str_t *name_out, core_str_t *day_out);
__attribute__((warn_unused_result)) bool night_lead_find_calm_next(const night_ctx *ctx, core_str_t *name_out, core_str_t *day_out);
__attribute__((warn_unused_result)) bool night_lead_match_next(const night_ctx *ctx, const night_lead_state *state, rows_place place, int64_t *night_out);
__attribute__((warn_unused_result)) size_t night_lead_clock(int64_t minutes, char output[NIGHT_LEAD_END_BYTES]);
void night_lead_parse_work(core_str_t work, struct lead_shift *shift);
__attribute__((warn_unused_result)) bool night_lead_run_emit(rows *builder, const night_ctx *ctx, const night_lead_state *state, night_lead_bufs *bufs);
__attribute__((warn_unused_result)) bool night_emit_lead_row(rows *builder, const struct lead_facts *facts, core_str_t link, const night_ctx *none_takes_place);
void night_lead_emit(rows *builder, const night_ctx *ctx, night_lead_bufs *bufs, night_lead_skip *skip);

void night_emit_put_trouble(rows *builder, uint32_t *counter, core_str_t prefix, core_str_t body);
void night_emit_root(rows *builder, const night_ctx *ctx);
void night_emit_running(rows *builder, const night_view *view);
void night_emit_work(rows *builder, const night_view *view, core_str_t event_id, uint64_t bits);
void night_emit_calm(rows *builder, const night_view *view);
void night_emit_troubles(rows *builder, const night_ctx *ctx);
void night_emit_over(rows *builder, const night_view *view);
void night_emit_ways(rows *builder, const night_ctx *ctx);
void night_emit_events(rows *builder, const night_view *view);
void night_emit_cal_failed(rows *builder);
void night_facts_emit(rows *builder, const night_ctx *ctx, night_slot slot);

#endif
