#ifndef SYSTEMS_DESK_WORK_SITE_REST_SRC_SITE_REST_INTERNAL_H
#define SYSTEMS_DESK_WORK_SITE_REST_SRC_SITE_REST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum {
    SITE_REST_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    SITE_REST_USEC_PER_SEC = 1000000,
    SITE_REST_SEC_PER_MIN = 60,
    SITE_REST_MIN_PER_DAY = 1440
};

typedef struct site_rest_rest_spec {
    int64_t until_us;
    uint32_t rest_length_s;
    uint32_t run_id;
    uint8_t stop_reason;
    uint8_t reserved[3];
} site_rest_rest_spec;

__attribute__((warn_unused_result)) const site_rest_state *site_rest_read_state(const ev_view *view);
__attribute__((warn_unused_result)) bool site_rest_emit_work_person_needed(ev_out *out, const work_person_needed *event);
__attribute__((warn_unused_result)) bool site_rest_emit_work_site_clear_refused(ev_out *out, const work_site_clear_refused *event);
__attribute__((warn_unused_result)) bool site_rest_emit_work_site_start_refused(ev_out *out, const work_site_start_refused *event);
__attribute__((warn_unused_result)) bool site_rest_emit_start_allowed(ev_out *out, const work_site_start_allowed *event);

__attribute__((warn_unused_result)) int64_t site_rest_add_sec_sat(int64_t base_us, uint32_t secs);
__attribute__((warn_unused_result)) uint64_t site_rest_next_order(uint64_t *counter);
__attribute__((warn_unused_result)) int64_t site_rest_utc_minute(int64_t now_us);
__attribute__((warn_unused_result)) bool site_rest_in_working_hours(const site_rest_state *state, int64_t now_us);
__attribute__((warn_unused_result)) bool site_rest_is_person_stop(uint8_t result, uint8_t next_action);
__attribute__((warn_unused_result)) uint32_t site_rest_effective_warn_s(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_effective_other_s(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_effective_gap_s(const site_rest_state *state);
__attribute__((warn_unused_result)) uint32_t site_rest_next_warning_rest_s(const site_rest_state *state, const site_rest_site *site,
                                                                           int64_t time_us);
void site_rest_record_warning(site_rest_site *site, int64_t time_us, uint32_t rest_s);
__attribute__((warn_unused_result)) uint32_t site_rest_count_recent_warnings(const site_rest_site *site, int64_t now_us);
__attribute__((warn_unused_result)) uint32_t site_rest_u32_from_u64(uint64_t value);

__attribute__((warn_unused_result)) site_rest_site *site_rest_find_site(site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) const site_rest_site *site_rest_find_site_const(const site_rest_state *state,
                                                                                    const uint8_t site_key[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) site_rest_site *site_rest_alloc_site(site_rest_state *state, const uint8_t site_key[WORK_HASH_BYTES],
                                                                         int64_t now_us);
void site_rest_record_run(site_rest_state *state, uint32_t run_id,
                          const uint8_t site_key[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) const uint8_t *site_rest_find_run_site(const site_rest_state *state, uint32_t run_id);

__attribute__((warn_unused_result)) const site_rest_item *site_rest_find_open_item(const site_rest_state *state,
                                                                                   const uint8_t site_key[WORK_HASH_BYTES],
                                                                                   uint8_t stop_reason);
__attribute__((warn_unused_result)) const site_rest_item *site_rest_oldest_item_for_site(const site_rest_state *state,
                                                                                         const uint8_t site_key[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) uint32_t site_rest_site_open_count(const site_rest_state *state,
                                                                       const uint8_t site_key[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) bool site_rest_has_matching_open(const site_rest_state *state,
                                                                     const uint8_t site_key[WORK_HASH_BYTES],
                                                                     uint8_t stop_reason);
void site_rest_extend_rest(site_rest_site *site, const site_rest_rest_spec *spec);

void site_rest_on_run_wanted(const ev_view *view, const ev_head *head,
                             const work_run_wanted *event, ev_out *out);
void site_rest_on_run_ended(const ev_view *view, const ev_head *head,
                            const work_run_ended *event, ev_out *out);
void site_rest_on_readback_ended(const ev_view *view, const ev_head *head,
                                 const work_readback_ended *event, ev_out *out);
void site_rest_on_site_cleared(const ev_view *view, const ev_head *head,
                               const work_site_cleared *event, ev_out *out);

void site_rest_state_on_run_started(site_rest_state *state, const ev_head *head,
                                    const work_run_started *event);
void site_rest_state_on_run_ended(site_rest_state *state, const ev_head *head,
                                  const work_run_ended *event);
void site_rest_state_on_readback_ended(site_rest_state *state, const ev_head *head,
                                       const work_readback_ended *event);
void site_rest_state_on_tick(site_rest_state *state, const ev_head *head,
                             const work_tick *event);
void site_rest_state_on_clock_tick(site_rest_state *state, const ev_head *head,
                                   const clock_tick *event);
void site_rest_state_on_rest_set(site_rest_state *state, const ev_head *head,
                                 const work_site_rest_set *event);
void site_rest_state_on_hours_set(site_rest_state *state, const ev_head *head,
                                  const work_site_hours_set *event);
void site_rest_state_on_person_needed(site_rest_state *state, const ev_head *head,
                                      const work_person_needed *event);
void site_rest_state_on_site_cleared(site_rest_state *state, const ev_head *head,
                                     const work_site_cleared *event);
void site_rest_state_on_enabled_set(site_rest_state *state, const ev_head *head,
                                    const work_site_enabled_set *event);
void site_rest_state_on_rested(site_rest_state *state, const ev_head *head,
                               const work_site_rested *event);
void site_rest_state_on_looking_set(site_rest_state *state, const ev_head *head,
                                    const work_site_looking_set *event);

#endif
