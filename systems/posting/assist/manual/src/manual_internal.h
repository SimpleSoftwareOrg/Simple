#ifndef SYSTEMS_POSTING_ASSIST_MANUAL_SRC_MANUAL_INTERNAL_H
#define SYSTEMS_POSTING_ASSIST_MANUAL_SRC_MANUAL_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/assist/manual/manual.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { MANUAL_SLOT_PUB_DUE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, MANUAL_SLOT_POST_WITHDRAWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1 };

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
void manual_manual_on_audited(void *state, const ev_head *head, const assist_manual_audited *event);
void manual_manual_on_post_withdrawn(void *state, const ev_head *head, const editorial_post_withdrawn *event);
void manual_manual_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event);
void manual_manual_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void manual_manual_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

const posting_content_state *manual_read_content(const ev_view *view);
const manual_state *manual_read_state(const ev_view *view);
bool manual_emit_opened(ev_out *out, const assist_manual_opened *event);
bool manual_emit_alerted(ev_out *out, const assist_manual_alerted *event);
bool manual_emit_closed(ev_out *out, const assist_manual_closed *event);
bool manual_emit_rejected(ev_out *out, const assist_rejected *event);
void manual_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out);
void manual_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event, ev_out *out);
void manual_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

#endif
