#ifndef SYSTEMS_POSTING_EDITORIAL_RULES_SRC_RULES_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_RULES_SRC_RULES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

typedef struct rules_span {
    const uint8_t *bytes;
    size_t length;
} rules_span;

typedef struct rules_match_pos {
    uint32_t offset;
    uint32_t length;
    uint32_t slot;
} rules_match_pos;

bool rules_all_zero(const uint8_t *bytes, size_t count);
posting_zone_setting rules_zone_setting(const rules_zone_set *zone);
bool rules_is_dst_at(const rules_zone_set *zone, int64_t utc);
int64_t rules_floor_div(int64_t numerator, int64_t denominator);
bool rules_add_i64_checked(int64_t left, int64_t right, int64_t *out);
bool rules_sub_i64_checked(int64_t left, int64_t right, int64_t *out);
uint8_t rules_to_u8(int64_t value);
uint16_t rules_to_u16(int64_t value);
int32_t rules_to_i32(int64_t value);
uint8_t rules_size_to_u8(size_t value);
uint32_t rules_size_to_u32(size_t value);

size_t rules_utf8_next(const uint8_t *bytes, size_t length, size_t offset, uint32_t *codepoint);
bool rules_utf8_validate(const uint8_t *bytes, size_t length, size_t *bad_offset);
uint32_t rules_fold_cp(uint32_t codepoint);
bool rules_is_word_cp(uint32_t codepoint);
bool rules_is_space_cp(uint32_t codepoint);
bool rules_prev_is_word(const uint8_t *bytes, size_t offset);
bool rules_terms_equal(rules_span left, rules_span right);

void rules_answer_clear(rules_text_answer *answer);
void rules_answer_refuse(rules_text_answer *answer, uint8_t reason, uint32_t offset, uint32_t length);
void rules_scan_terms(const rules_state *state, rules_span text, rules_text_answer *answer);
void rules_scan_prices(rules_span text, rules_text_answer *answer);
bool rules_ends_word(rules_span text, size_t end_off);
bool rules_price_starts_word(rules_span text, size_t offset);
bool rules_price_ends_word(rules_span text, size_t end_off);
size_t rules_skip_spaces(rules_span text, size_t offset);
bool rules_match_folded(rules_span text, size_t offset, rules_span seq, size_t *out_end);
bool rules_entry_line_at(rules_span text, size_t offset, rules_match_pos *pos);
bool rules_free_entry_at(rules_span text, size_t offset, rules_match_pos *pos);

void editorial_rules_rules_on_zone_set(void *raw_state, const ev_head *head, const editorial_rule_zone_set *event);
void editorial_rules_rules_on_cadence_set(void *raw_state, const ev_head *head,
                                          const editorial_rule_cadence_set *event);
void editorial_rules_rules_on_add_quiet(void *raw_state, const ev_head *head, const editorial_rule_quiet_date *event);
void editorial_rules_rules_on_del_quiet(void *raw_state, const ev_head *head, const editorial_rule_quiet_date *event);
void editorial_rules_rules_on_term_added(void *raw_state, const ev_head *head, const editorial_rule_term *event,
                                         ev_bytes tail);
void editorial_rules_rules_on_term_removed(void *raw_state, const ev_head *head, const editorial_rule_term *event,
                                           ev_bytes tail);
void editorial_rules_rules_on_slot_set(void *raw_state, const ev_head *head, const editorial_rule_slot_set *event);
void editorial_rules_rules_on_slot_removed(void *raw_state, const ev_head *head,
                                           const editorial_rule_slot_removed *event);
void editorial_rules_rules_on_week_batch_set(void *raw_state, const ev_head *head,
                                             const editorial_rule_week_batch *event);

#endif
