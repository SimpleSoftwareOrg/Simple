#ifndef SYSTEMS_MONEY_MONEY_COSTS_FILL_SRC_COSTS_FILL_PART_H
#define SYSTEMS_MONEY_MONEY_COSTS_FILL_SRC_COSTS_FILL_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/costs_enter.h"
#include "systems/money/money/costs_fill/costs_fill.h"
#include "systems/money/money/costs_gaps/costs_gaps.h"
#include "systems/money/money/costs_words/costs_words.h"

enum {
    COSTS_FILL_PEOPLE_MAX = 9,
    COSTS_FILL_HOURS_PER_PERSON = 24,
    COSTS_FILL_HOURS_QUARTERS_MAX = COSTS_FILL_HOURS_PER_PERSON * COSTS_FILL_PEOPLE_MAX * MONEY_COSTS_QUARTERS,
    COSTS_FILL_DIGEST_HEAD = 16,
    COSTS_FILL_DIGEST_ROW = 45,
    COSTS_FILL_DIGEST_BYTES = COSTS_FILL_DIGEST_HEAD + COSTS_ASK_FILL_MAX * COSTS_FILL_DIGEST_ROW,
    COSTS_FILL_EVENT_BYTES = 56,
    COSTS_FILL_SHIFT_BYTES = 32,
    COSTS_FILL_CHAIN_BYTES = 32 + COSTS_FILL_EVENT_BYTES + MONEY_VENUE_PER_EVENT * COSTS_FILL_SHIFT_BYTES,
    COSTS_FILL_ERR_BYTES = 512
};

_Static_assert(COSTS_GAPS_SAVE_MAX == COSTS_ASK_FILL_MAX, "one gap fits one fill save");

typedef struct costs_fill_row {
    money_costs_entry_set said;
    const costs_entry *old;
    uint32_t line;
    int32_t day;
    int32_t nearest_day;
    int32_t gap_since_day;
    uint16_t vat;
    uint8_t how;
    bool has_vat;
    bool has_amount;
    bool has_number;
    bool has_event;
    bool from_gap_usual;
    bool rate_nearest;
    bool unchanged;
    bool grouped;
    bool vat_shared_ok;
} costs_fill_row;

typedef struct costs_fill_gap_room {
    costs_month_scratch scratch;
    costs_gaps gaps;
} costs_fill_gap_room;

typedef struct costs_fill_state {
    costs_enter_room *enter;
    costs_fill_row rows[COSTS_ASK_FILL_MAX];
    costs_enter_call scratch_call;
    args_reader inner_reader;
    costs_ask_in inner_input;
    costs_night_event seen_event;
    money_venue_shifts_shift seen_shifts[MONEY_VENUE_PER_EVENT];
    uint8_t seen_chain[COSTS_FILL_CHAIN_BYTES];
    uint8_t digest_buf[COSTS_FILL_DIGEST_BYTES];
    char err_saved[COSTS_FILL_ERR_BYTES];
    uint32_t gap_open_lines[COSTS_GAP_LINES_MAX];
    uint32_t gap_open_count;
} costs_fill_state;

typedef struct costs_fill_call {
    costs_ask_work work;
    costs_fill_state *state;
    core_str_t reason;
    int32_t first;
    int32_t last;
    uint32_t count;
    uint32_t write_count;
    uint32_t vat_mismatch_row;
    uint32_t row_vat_mismatch_row;
    uint16_t vat;
    uint16_t vat_mismatch_known;
    uint16_t row_vat_mismatch_known;
    bool has_vat;
    bool has_any_row_vat;
    bool vat_used;
    bool vat_mismatch;
    bool row_vat_used;
    bool row_vat_mismatch;
    bool is_gap;
    bool gap_is_line;
    bool gap_is_night;
    bool gap_vat_known;
    int32_t gap_night_day;
} costs_fill_call;

typedef struct costs_fill_gap_item {
    int64_t amount;
    uint32_t number;
    uint16_t vat;
    uint8_t place;
    bool has_number;
    bool has_amount;
    bool has_vat;
    uint8_t reserved[6];
} costs_fill_gap_item;

typedef struct costs_fill_gap_answer {
    core_str_t key;
    costs_fill_gap_item items[COSTS_GAP_LINES_MAX];
    uint32_t item_count;
    bool has_usual;
    bool usual_val;
    bool has_answers;
    uint8_t reserved;
} costs_fill_gap_answer;

void costs_fill_refuse_row(costs_fill_call *call, uint32_t index, uint32_t line, const char *words);
void costs_fill_prefix_error(costs_fill_call *call, uint32_t index, core_str_t line_name, bool raw_name);
__attribute__((warn_unused_result)) bool costs_fill_read_month(costs_fill_call *call);
__attribute__((warn_unused_result)) bool costs_fill_read_common(costs_fill_call *call);
void costs_fill_finish(costs_fill_call *call);

__attribute__((warn_unused_result)) bool costs_fill_read_rows(costs_fill_call *call);
__attribute__((warn_unused_result)) bool costs_fill_settle_rows(costs_fill_call *call);
__attribute__((warn_unused_result)) bool costs_fill_resolve_figures(costs_fill_call *call, uint32_t index, costs_enter_call *sub);
__attribute__((warn_unused_result)) bool costs_fill_check_unused_vat(costs_fill_call *call);

__attribute__((warn_unused_result)) bool costs_fill_read_gap(costs_fill_call *call, costs_fill_gap_answer *answer);
__attribute__((warn_unused_result)) bool costs_fill_expand_gap(costs_fill_call *call, const costs_fill_gap_answer *answer);
__attribute__((warn_unused_result)) bool costs_fill_add_line_rows(costs_fill_call *call, const costs_fill_row *base);
__attribute__((warn_unused_result)) bool costs_fill_number_fits(costs_fill_call *call, uint32_t index, uint32_t line,
                                                                const costs_fill_gap_item *item);
__attribute__((warn_unused_result)) bool costs_fill_expand_night(costs_fill_call *call, const costs_gap *gap,
                                                                 const costs_fill_gap_answer *answer);
void costs_fill_night_head(costs_fill_call *call, const char *head);
void costs_fill_night_open(costs_fill_call *call);

void costs_fill_describe(costs_fill_call *call, const char *head);
__attribute__((warn_unused_result)) bool costs_fill_seen_of(costs_fill_call *call, int64_t *out);
void costs_fill_settle(costs_fill_call *call, int64_t current);

#endif
