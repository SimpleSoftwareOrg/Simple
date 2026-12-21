#ifndef SYSTEMS_DESK_WORK_CLUB_CALLS_SRC_CLUB_CALLS_INTERNAL_H
#define SYSTEMS_DESK_WORK_CLUB_CALLS_SRC_CLUB_CALLS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/club_calls/club_calls.h"

enum {
    CLUB_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CLUB_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CLUB_SLOT_OUTCALL_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CLUB_SLOT_OUTCALL_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    CLUB_SLOT_OUTCALL_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    CLUB_SLOT_OUTCALL_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    CLUB_SLOT_OUTCALL_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    CLUB_SLOT_OUTCALL_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    CLUB_SLOT_CONSOLE_UNLOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    CLUB_SLOT_MONITOR_UP = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    CLUB_SLOT_MONITOR_DOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    CLUB_USEC_PER_SEC = 1000000,
    CLUB_SEC_PER_MIN = 60,
    CLUB_MIN_PER_DAY = 1440,
    CLUB_DEFAULT_CLAIM_WAIT_S = 10
};

typedef struct club_calls_outer_out {
    core_str_t text;
    uint8_t is_error;
    uint8_t rpc_error;
    uint8_t err_code;
    uint8_t reserved[5];
} club_calls_outer_out;

typedef struct club_calls_report_spec {
    uint8_t job_id[WORK_CLUB_ID_BYTES];
    uint8_t pub_id[WORK_CLUB_ID_BYTES];
    uint64_t lease_seq;
    uint32_t run_id;
    uint8_t result;
    uint8_t stop_reason;
    uint8_t submitted;
    uint8_t bad_job;
    uint8_t reason_detail;
    uint8_t include_evidence;
} club_calls_report_spec;

typedef struct club_calls_key_row {
    const char *name;
    uint8_t code;
} club_calls_key_row;

const club_calls_state *club_calls_read_state(const ev_view *view);
bool club_calls_emit_want(ev_out *out, const outcall_want *event);
unsigned char *club_calls_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
bool club_calls_emit_result(ev_out *out, const outcall_result *event);
bool club_calls_emit_run_wanted(ev_out *out, const work_run_wanted *event);
bool club_calls_emit_stop_wanted(ev_out *out, const work_run_stop_wanted *event);
unsigned char *club_calls_emit_job_claimed(ev_out *out, const work_club_job_claimed *event, uint32_t tail_bytes);
unsigned char *club_calls_emit_job_content(ev_out *out, const work_club_job_content *event, uint32_t tail_bytes);
unsigned char *club_calls_emit_report_queued(ev_out *out, const work_club_report_queued *event, uint32_t tail_bytes);
bool club_calls_emit_report_done(ev_out *out, const work_club_report_done *event);
bool club_calls_emit_claim_done(ev_out *out, const work_club_claim_done *event);

uint8_t club_calls_u8_of(uint32_t value); uint16_t club_calls_u16_of(uint32_t value); uint32_t club_calls_u32_of(size_t value);
uint32_t club_calls_sat_sub_u32(uint32_t left, uint64_t right); uint32_t club_calls_inc_u32(uint32_t value);
bool club_calls_all_zero(const uint8_t *bytes, size_t count); bool club_calls_str_lit(core_str_t text, const char *lit);
uint8_t club_calls_lookup_key(const club_calls_key_row *rows, size_t count, core_str_t key);
void club_calls_hex_encode(const uint8_t *src, size_t count, char *dst);
bool club_calls_hex_decode(core_str_t text, uint8_t *dst, size_t expected_bytes);
bool club_calls_parse_u64(core_str_t text, uint64_t *value); bool club_calls_parse_i64(core_str_t text, int64_t *value);
bool club_calls_path_valid(core_str_t path); bool club_calls_secret_name_valid(core_str_t name); bool club_calls_url_valid(core_str_t url);
bool club_calls_config_valid(const work_club_config_set *header, ev_bytes tail, club_calls_config_text *parts);
const char *club_calls_report_reason_text(const work_club_report_queued *head); const char *club_calls_result_name(uint8_t result);
uint32_t club_calls_effective_base_s(const club_calls_config *config); uint32_t club_calls_effective_max_s(const club_calls_config *config);
uint32_t club_calls_effective_budget_ms(const club_calls_config *config); uint32_t club_calls_next_call_id(const club_calls_state *state);
uint8_t club_calls_map_run_stop(uint8_t stop_reason); uint8_t club_calls_map_site_refuse(uint8_t reason); uint8_t club_calls_map_reject(uint16_t reason);
void club_calls_tick_timer(uint32_t *wait_s, uint8_t *fresh, uint64_t advance);
uint8_t club_calls_classify_error(core_str_t text);
bool club_calls_json_parse_inner(const club_calls_parse_in *input, core_str_t text,
                                 club_calls_done_arg *done, club_calls_job *job);
bool club_calls_json_parse_outer(core_str_t body, unsigned char *text_room, size_t text_cap,
                                 club_calls_outer_out *outer);

void club_calls_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void club_calls_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void club_calls_on_config_set(const ev_view *view, const ev_head *head, const work_club_config_set *event, ev_out *out);
void club_calls_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void club_calls_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
void club_calls_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void club_calls_on_run_ended(const ev_view *view, const ev_head *head, const work_run_ended *event, ev_out *out);
void club_calls_on_content_failed(const ev_view *view, const ev_head *head, const work_content_failed *event, ev_out *out);
void club_calls_on_site_refused(const ev_view *view, const ev_head *head, const work_site_start_refused *event, ev_out *out);
void club_calls_on_rejected(const ev_view *view, const ev_head *head, const work_rejected *event, ev_out *out);
void club_calls_on_unlocked(const ev_view *view, const ev_head *head, const guest_console_unlocked *event, ev_out *out);
void club_calls_on_monitor_up(const ev_view *view, const ev_head *head, const guest_monitor_up *event, ev_out *out);

void club_calls_state_on_config_set(club_calls_state *state, const ev_head *head, const work_club_config_set *event, ev_bytes tail);
void club_calls_state_on_hours_set(club_calls_state *state, const ev_head *head, const work_site_hours_set *event);
void club_calls_state_on_locked(club_calls_state *state, const ev_head *head, const work_guest_console_locked *event);
void club_calls_state_on_unlocked(club_calls_state *state, const ev_head *head, const guest_console_unlocked *event);
void club_calls_state_on_monitor_up(club_calls_state *state, const ev_head *head, const guest_monitor_up *event);
void club_calls_state_on_monitor_down(club_calls_state *state, const ev_head *head, const guest_monitor_down *event);
void club_calls_state_on_want(club_calls_state *state, const ev_head *head, const outcall_want *event);
void club_calls_state_on_go(club_calls_state *state, const ev_head *head, const outcall_go *event);
void club_calls_state_on_result(club_calls_state *state, const ev_head *head, const outcall_result *event);
void club_calls_state_on_done(club_calls_state *state, const ev_head *head, const outcall_done *event);
void club_calls_state_on_job_claimed(club_calls_state *state, const ev_head *head, const work_club_job_claimed *event, ev_bytes tail);
void club_calls_state_on_job_content(club_calls_state *state, const ev_head *head, const work_club_job_content *event, ev_bytes tail);
void club_calls_state_on_fail_detail(club_calls_state *state, const ev_head *head, const work_club_fail_detail *event);
void club_calls_state_on_claim_done(club_calls_state *state, const ev_head *head, const work_club_claim_done *event);
void club_calls_state_on_report_queued(club_calls_state *state, const ev_head *head, const work_club_report_queued *event, ev_bytes tail);
void club_calls_state_on_report_done(club_calls_state *state, const ev_head *head, const work_club_report_done *event);
void club_calls_state_on_run_wanted(club_calls_state *state, const ev_head *head, const work_run_wanted *event);
void club_calls_state_on_run_started(club_calls_state *state, const ev_head *head, const work_run_started *event);
void club_calls_state_on_gate_opened(club_calls_state *state, const ev_head *head, const work_gate_opened *event);
void club_calls_state_on_rb_started(club_calls_state *state, const ev_head *head, const work_readback_started *event);
void club_calls_state_on_rb_ended(club_calls_state *state, const ev_head *head, const work_readback_ended *event, ev_bytes tail);
void club_calls_state_on_frame(club_calls_state *state, const ev_head *head, const work_guest_screen_frame *event);
void club_calls_state_on_run_ended(club_calls_state *state, const ev_head *head, const work_run_ended *event);
void club_calls_state_on_site_refused(club_calls_state *state, const ev_head *head, const work_site_start_refused *event);
void club_calls_state_on_stop_wanted(club_calls_state *state, const ev_head *head, const work_run_stop_wanted *event);
void club_calls_state_on_tick(club_calls_state *state, const ev_head *head, const clock_tick *event);
void club_calls_state_on_wake(club_calls_state *state, const ev_head *head, const clock_wake *event);
void club_calls_state_on_started(club_calls_state *state, const ev_head *head, const ev_started *event);

#endif
