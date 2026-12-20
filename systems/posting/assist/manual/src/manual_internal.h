#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_SRC_MANUAL_INTERNAL_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_SRC_MANUAL_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/assist/manual/manual.h"

static const uint32_t MANUAL_NO_SLOT = 0xFFFFFFFFu;

bool manual_all_zero(const void *bytes, size_t count);
bool manual_url_matches_base(const manual_state *state, const char *url, uint16_t url_bytes);
void manual_clear_outcome(manual_outcome *outcome);
bool manual_emit_reject(manual_outcome *outcome, const uint8_t subject[ASSIST_ID_BYTES], uint8_t reason);
bool manual_emit_fixed(manual_outcome *outcome, uint16_t kind, const void *value, uint32_t bytes);
bool manual_emit_tailed(manual_outcome *outcome, uint16_t kind, ev_bytes fixed, ev_bytes tail);
uint8_t manual_u8_of_u32(uint32_t value);
uint16_t manual_u16_of_size(size_t value);
uint32_t manual_u32_of_size(size_t value);

uint32_t manual_safe_open_count(const manual_state *state);
uint32_t manual_find_free_open_slot(const manual_state *state);
uint32_t manual_find_open_by_pub(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]);
uint32_t manual_find_history_by_pub(const manual_state *state, const uint8_t pub_id[ASSIST_ID_BYTES]);

void manual_manual_on_opened(void *state, const ev_head *head, const assist_manual_opened *event);
void manual_manual_on_link_recorded(void *state, const ev_head *head, const assist_manual_link_recorded *event,
                                    ev_bytes tail);
void manual_manual_on_closed(void *state, const ev_head *head, const assist_manual_closed *event);
void manual_manual_on_alerted(void *state, const ev_head *head, const assist_manual_alerted *event);

#endif
