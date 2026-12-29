#ifndef SYSTEMS_DESK_WORK_CLUB_CALLS_CLUB_CALLS_H
#define SYSTEMS_DESK_WORK_CLUB_CALLS_CLUB_CALLS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/shared/club_calls_parse/club_calls_parse.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { CLUB_SERVICE = 1, CLUB_GO_SLOTS = 4 };
enum { CLUB_PHASE_IDLE = 0, CLUB_PHASE_CLAIMING = 1, CLUB_PHASE_STARTING = 2, CLUB_PHASE_RUNNING = 3, CLUB_PHASE_REPORTING = 4 };
enum {
    CLUB_REQ_JSON_MAX = 4096, CLUB_REQ_PATH_MAX = 192, CLUB_REQ_AUTH_MAX = 192, CLUB_REQ_BODY_MAX = 4224,
    CLUB_REQ_TAIL_MAX = 4992,
    CLUB_REQ_ARENA_BYTES = CLUB_REQ_JSON_MAX + CLUB_REQ_PATH_MAX + CLUB_REQ_AUTH_MAX + CLUB_REQ_BODY_MAX,
    CLUB_SCRATCH_BYTES = CLUB_PARSE_WORK_BYTES + CLUB_PARSE_OUT_ROOM
};

typedef struct club_calls_config {
    uint32_t lease_renew_s, report_backoff_base_s, report_backoff_max_s;
    uint16_t host_bytes, path_bytes, secret_name_bytes, budget_ms;
    uint8_t configured, reserved[3];
    char host[WORK_CLUB_HOST_MAX + 1];
    char path[WORK_CLUB_PATH_MAX + 1];
    char secret_name[WORK_CLUB_SECRET_MAX + 1];
} club_calls_config;

typedef struct club_calls_pending_report {
    work_club_report_queued head;
    uint8_t evidence[WORK_CLUB_EVIDENCE_MAX][WORK_CLUB_HASH_BYTES];
    char url[WORK_CLUB_URL_MAX];
} club_calls_pending_report;

typedef struct club_calls_go_slot {
    uint64_t go_seq;
    uint64_t lease_seq;
    uint32_t call;
    uint16_t operation;
    uint8_t used;
    uint8_t answered;
    uint8_t job_id[WORK_CLUB_ID_BYTES];
} club_calls_go_slot;

typedef struct club_calls_counters {
    uint32_t claims_sent, claims_empty, claims_job, bad_jobs;
    uint32_t reports_sent, reports_acked, reports_dropped, renews_sent;
    uint32_t renews_ok, leases_lost, refused_count, transient_fails;
} club_calls_counters;

typedef struct club_calls_state {
    club_calls_config config;
    club_calls_job active_job;
    club_calls_job staged_job;
    club_calls_pending_report report;
    club_calls_go_slot gos[CLUB_GO_SLOTS];
    club_calls_counters counters;
    uint64_t active_lease_seq;
    int64_t last_tick_time_us;
    uint32_t next_call, active_call, active_run_id, retry_wait_s;
    uint32_t claim_wait_s, renew_wait_s, report_attempts, wake_s;
    uint16_t work_start_min, work_end_min, active_op, url_len;
    uint8_t phase, console_locked, hours_enabled, run_active, staged_valid, call_in_flight;
    uint8_t submitted, readback_live, lease_lost, evidence_count, retry_fresh, claim_fresh;
    uint8_t renew_fresh, has_report, has_active_job, monitor_down, has_fail_detail;
    work_club_fail_detail fail_detail;
    uint8_t evidence[WORK_CLUB_EVIDENCE_MAX][WORK_CLUB_HASH_BYTES];
    char readback_url[WORK_CLUB_URL_MAX];
} club_calls_state;

typedef struct club_calls_req_in {
    const club_calls_state *state;
    const ev_head *head;
    const outcall_go *event;
} club_calls_req_in;

typedef struct club_calls_req_out {
    outcall_request_headers fixed;
    unsigned char *tail;
    uint32_t tail_cap;
    uint32_t tail_bytes;
} club_calls_req_out;

typedef struct club_calls_parse_in {
    const outcall_answered_headers *event;
    core_str_t body;
    unsigned char *scratch;
    size_t scratch_cap;
    uint16_t operation;
    uint8_t reserved[6];
} club_calls_parse_in;

typedef struct club_calls_parse_out {
    outcall_result result;
    club_calls_job job;
    uint8_t has_job;
    uint8_t reserved[7];
} club_calls_parse_out;

typedef struct club_calls_config_text {
    core_str_t host;
    core_str_t path;
    core_str_t secret_name;
} club_calls_config_text;

_Static_assert(sizeof(club_calls_done_arg) == OUTCALL_DONE_ARG_BYTES, "club_calls_done_arg is 48 bytes");
_Static_assert(sizeof(club_calls_parse_out) <= CLUB_PARSE_OUT_ROOM, "club_calls_parse_out fits scratch room");
_Static_assert(sizeof(club_calls_state) <= EV_MAX_STATE_BYTES, "club_calls_state fits EV_MAX_STATE_BYTES");

__attribute__((warn_unused_result)) uint32_t club_calls_pack_config(const work_club_config_set *header, const club_calls_config_text *parts,
                                                                    unsigned char *buffer, uint32_t buffer_bytes);
__attribute__((warn_unused_result)) uint32_t club_calls_build_request(const club_calls_req_in *input, unsigned char *scratch, size_t scratch_bytes,
                                                                      club_calls_req_out *built);
__attribute__((warn_unused_result)) bool club_calls_parse_answer(const club_calls_parse_in *input, club_calls_parse_out *parsed);

__attribute__((warn_unused_result)) uint8_t club_calls_phase(const club_calls_state *state);
__attribute__((warn_unused_result)) bool club_calls_is_configured(const club_calls_state *state);
__attribute__((warn_unused_result)) bool club_calls_console_locked(const club_calls_state *state);
__attribute__((warn_unused_result)) bool club_calls_has_pending_report(const club_calls_state *state);
__attribute__((warn_unused_result)) uint64_t club_calls_pending_lease(const club_calls_state *state);
__attribute__((warn_unused_result)) uint32_t club_calls_report_attempts(const club_calls_state *state);
__attribute__((warn_unused_result)) uint32_t club_calls_backoff_delay(const club_calls_config *config, uint32_t attempts);
__attribute__((warn_unused_result)) bool club_calls_hours_allow(const club_calls_state *state, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need club_calls_need(const club_calls_state *state, int64_t time_us);
__attribute__((warn_unused_result)) const club_calls_counters *club_calls_get_counters(const club_calls_state *state);

extern const ev_module club_calls_module;

#endif
