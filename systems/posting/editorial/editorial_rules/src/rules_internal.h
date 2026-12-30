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

void rules_note_weekdays(rules_state *state, uint8_t channel, uint8_t before, uint64_t log_pos);
void rules_note_date(rules_state *state, uint64_t log_pos);
__attribute__((warn_unused_result)) bool rules_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) posting_zone_setting rules_zone_setting(const rules_zone_set *zone);
__attribute__((warn_unused_result)) bool rules_is_dst_at(const rules_zone_set *zone, int64_t utc);
__attribute__((warn_unused_result)) int64_t rules_floor_div(int64_t numerator, int64_t denominator);
__attribute__((warn_unused_result)) bool rules_add_i64_checked(int64_t left, int64_t right, int64_t *out);
__attribute__((warn_unused_result)) bool rules_sub_i64_checked(int64_t left, int64_t right, int64_t *out);
__attribute__((warn_unused_result)) uint8_t rules_to_u8(int64_t value);
__attribute__((warn_unused_result)) uint16_t rules_to_u16(int64_t value);
__attribute__((warn_unused_result)) int32_t rules_to_i32(int64_t value);
__attribute__((warn_unused_result)) uint8_t rules_size_to_u8(size_t value);
__attribute__((warn_unused_result)) uint32_t rules_size_to_u32(size_t value);

void rules_store_zone(rules_state *state, const rules_zone_set *zone);
__attribute__((warn_unused_result)) bool rules_quiet_date_find(const rules_state *state, int32_t local_day, uint32_t *out_index);
void rules_quiet_date_erase(rules_state *state, uint32_t found);
__attribute__((warn_unused_result)) uint8_t rules_term_add_check(const rules_state *state, rules_span term, uint32_t *out_slot);
void rules_store_term_at(rules_state *state, uint32_t slot, rules_span term);
__attribute__((warn_unused_result)) uint8_t rules_term_remove_check(const rules_state *state, rules_span term, uint32_t *out_slot);
void rules_clear_term_at(rules_state *state, uint32_t slot);
__attribute__((warn_unused_result)) uint8_t rules_slot_set_check(const rules_state *state, const rules_slot_set *slot,
                                                                  uint32_t *out_index, bool *out_exists);
void rules_store_slot_at(rules_state *state, uint32_t index, bool exists, const rules_slot_set *slot);
__attribute__((warn_unused_result)) uint8_t rules_week_batch_check(const rules_state *state, uint8_t channel, uint8_t enabled);
void rules_store_week_batch(rules_state *state, uint8_t channel, uint8_t enabled);

void rules_answer_clear(rules_text_answer *answer);
void rules_answer_refuse(rules_text_answer *answer, uint8_t reason, uint32_t offset, uint32_t length);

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
