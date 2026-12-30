#ifndef SYSTEMS_DESK_SYSTEM_TESTS_DESK_SYS_KIT_H
#define SYSTEMS_DESK_SYSTEM_TESTS_DESK_SYS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/guest/input/input.h"
#include "systems/desk/guest/screen/screen.h"
#include "systems/desk/system/desk_system.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/content_bind/content_bind.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/landmark_check/landmark_check.h"
#include "systems/desk/work/page_run/page_run.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/site_rest/site_rest.h"
#include "systems/desk/work/verify/verify.h"
#include "systems/desk/work/verify_client/verify_client.h"

enum {
    DESK_KIT_KINDS = 256,
    DESK_KIT_REFS = 512,
    DESK_KIT_INSTANCES = 16,
    DESK_KIT_AREA_BYTES = 4194304,
    DESK_KIT_JOURNAL_BYTES = 1048576,
    DESK_KIT_SCRATCH_BYTES = CBIND_SCRATCH_BYTES + 4096,
    DESK_KIT_BLOB_MAX = 32768,
    DESK_KIT_REQ_BODY_MAX = 4224,
    DESK_KIT_QUEUE_CAP = 64,
    DESK_KIT_PAYLOAD_MAX = 8192,
    DESK_KIT_RUN_ENDS_MAX = 16,
    DESK_KIT_RB_ENDS_MAX = 16,
    DESK_KIT_REPORTS_MAX = 16,
    DESK_KIT_DRV_TRACE_MAX = 256,
    DESK_KIT_BLOB_SLOTS = 8
};

typedef struct desk_kit_driver_ev {
    uint16_t kind;
    uint16_t key_code;
    uint8_t button;
    uint8_t pressed;
    uint16_t reserved;
    uint32_t pos_x;
    uint32_t pos_y;
    uint32_t delay_us;
    uint32_t pad_end;
} desk_kit_driver_ev;

typedef struct desk_kit_blob {
    uint8_t hash[32];
    uint32_t bytes;
    uint8_t present;
    uint8_t reserved[3];
    unsigned char data[DESK_KIT_BLOB_MAX];
} desk_kit_blob;

typedef struct desk_kit_queued {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    int64_t time_us;
    unsigned char payload[DESK_KIT_PAYLOAD_MAX];
} desk_kit_queued;

typedef struct desk_kit_counters {
    uint32_t driver_moves;
    uint32_t driver_buttons;
    uint32_t driver_keys;
    uint32_t driver_while_locked;
    uint32_t driver_after_lock;
    uint32_t driver_without_landmark;
    uint32_t captures_wanted;
    uint32_t captures_while_locked;
    uint32_t captures_after_lock;
    uint32_t captures_without_landmark;
    uint32_t submit_intents;
    uint32_t submit_in_run;
    uint32_t submit_max_per_run;
    uint32_t submit_while_locked;
    uint32_t submit_while_gate_closed;
    uint32_t gate_opened_count;
    uint32_t gate_refused_count;
    uint32_t run_ended_count;
    uint32_t rb_started_count;
    uint32_t rb_ended_count;
    uint32_t person_needed_count;
    uint32_t site_refused_count;
    uint32_t rejected_count;
    uint32_t preview_ended_count;
    uint32_t stop_req_count;
    uint32_t steps_started;
    uint32_t club_req_count;
    uint32_t club_report_queued_count;
    uint32_t club_report_done_count;
    uint32_t club_claim_done_count;
    uint32_t club_stop_wanted_count;
    uint32_t guest_clock_wakes;
    uint32_t work_clock_wakes;
} desk_kit_counters;

typedef struct desk_sys_kit {
    desk_system_binding binding;
    const ev_system *systems[1];
    ev_application application;
    evplan plan;
    evwire_report report;
    _Alignas(8) evplan_kind kinds[DESK_KIT_KINDS];
    _Alignas(8) evplan_ref refs[DESK_KIT_REFS];
    _Alignas(8) evplan_instance instances[DESK_KIT_INSTANCES];
    _Alignas(8) unsigned char area[DESK_KIT_AREA_BYTES];
    _Alignas(8) unsigned char journal[DESK_KIT_JOURNAL_BYTES];
    _Alignas(8) unsigned char scratch[DESK_KIT_SCRATCH_BYTES];
    _Alignas(8) unsigned char work_buf[DESK_KIT_BLOB_MAX + 128];
    evstep_page pages[EVSTEP_BLOB_WINDOWS];
    desk_kit_blob blob;
    desk_kit_blob extra_blobs[DESK_KIT_BLOB_SLOTS];
    uint32_t blob_slot_cursor;
    uint32_t journal_used;
    uint64_t next_seq;
    int64_t time_us;
    uint32_t queue_head;
    uint32_t queue_count;
    desk_kit_queued queue[DESK_KIT_QUEUE_CAP];
    desk_kit_queued active_item;
    desk_kit_counters counts;
    uint8_t gate_open_track;
    uint8_t lock_seen;
    uint8_t landmark_passed_since_lock;
    uint8_t seen_passed_landmark;
    uint8_t has_pending_input;
    uint8_t has_pending_screen;
    uint8_t has_pending_landmark;
    uint8_t has_pending_verify;
    uint8_t has_pending_preview;
    uint8_t has_pending_readback;
    uint8_t has_last_site_refused;
    uint8_t has_last_stop_detail;
    uint8_t has_pending_req;
    uint8_t has_pending_stage;
    uint8_t reserved_flags;
    uint64_t pending_input_id;
    work_media_stage_wanted pending_stage;
    work_club_fail_detail last_fail_detail;
    uint8_t has_fail_detail;
    uint8_t fail_detail_pad[7];
    outcall_request_headers pending_req;
    uint32_t pending_req_body_len;
    uint8_t pending_req_header_count;
    uint8_t pending_req_header_pad[3];
    char pending_req_header_names[4][41];
    char pending_req_header_values[4][257];
    char pending_req_body[DESK_KIT_REQ_BODY_MAX];
    work_club_report_queued reports[DESK_KIT_REPORTS_MAX];
    work_club_report_done last_report_done;
    work_club_claim_done last_claim_done;
    work_run_stop_wanted last_stop_wanted;
    uint32_t pending_screen_step;
    guest_console_landmark_wanted pending_landmark;
    work_verify_asked pending_verify;
    work_verify_asked pending_readback;
    work_preview_asked pending_preview;
    work_preview_ended last_preview_ended;
    work_run_stop_detail last_stop_detail;
    work_gate_result last_gate_result;
    work_site_start_refused last_site_refused;
    work_person_needed last_person_needed;
    work_run_ended run_ends[DESK_KIT_RUN_ENDS_MAX];
    work_readback_ended rb_ends[DESK_KIT_RB_ENDS_MAX];
    char last_rb_url[WORK_READBACK_URL_MAX];
    uint16_t last_rb_url_len;
    uint16_t reserved_pad;
    uint32_t last_step_records;
    evstep_rc last_step_rc;
    uint32_t drv_trace_count;
    uint32_t drv_trace_overflow;
    desk_kit_driver_ev drv_trace[DESK_KIT_DRV_TRACE_MAX];
} desk_sys_kit;

enum {
    DESK_KIT_JHEAD_BYTES = 32
};

typedef struct desk_kit_journal_head {
    uint16_t kind;
    uint16_t reserved_low;
    uint32_t len;
    int64_t time_us;
    uint64_t seq;
    uint64_t cause;
} desk_kit_journal_head;

_Static_assert(sizeof(desk_kit_journal_head) == DESK_KIT_JHEAD_BYTES, "journal head is 32 bytes");

void desk_sys_kit_describe(desk_sys_kit *kit);
void desk_sys_kit_describe_num(desk_sys_kit *kit, uint16_t system_number);
__attribute__((warn_unused_result)) evplan_rc desk_sys_kit_build(desk_sys_kit *kit, evwire_mode mode);
__attribute__((warn_unused_result)) bool desk_sys_kit_open(desk_sys_kit *kit);
__attribute__((warn_unused_result)) bool desk_sys_kit_open_num(desk_sys_kit *kit, uint16_t system_number);
void desk_sys_kit_fill(uint8_t *dest, uint32_t count, uint8_t seed);

__attribute__((warn_unused_result)) bool desk_sys_kit_step(desk_sys_kit *kit, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool desk_sys_kit_req_header_is(const desk_sys_kit *kit, uint8_t index, const char *name, const char *value);
__attribute__((warn_unused_result)) bool desk_sys_kit_restart(desk_sys_kit *kit, uint64_t starts);
__attribute__((warn_unused_result)) bool desk_sys_kit_journal_append(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload);
__attribute__((warn_unused_result)) bool desk_sys_kit_enqueue(desk_sys_kit *kit, uint16_t kind, const void *payload, uint32_t len);
void desk_sys_kit_observe_and_bridge(desk_sys_kit *kit, const ev_head *head, const unsigned char *payload);

__attribute__((warn_unused_result)) bool desk_sys_kit_drain_input(desk_sys_kit *kit);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_screen(desk_sys_kit *kit, uint8_t hash_seed);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_landmark(desk_sys_kit *kit, uint8_t passed);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_landmark_verify(desk_sys_kit *kit, uint8_t answer_code);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_verify(desk_sys_kit *kit, uint8_t answer_code);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_readback(desk_sys_kit *kit, uint8_t answer_code);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_preview(desk_sys_kit *kit, uint8_t answer_code);
__attribute__((warn_unused_result)) bool desk_sys_kit_unlock_site(desk_sys_kit *kit, uint16_t site_id, uint8_t hash_seed);
__attribute__((warn_unused_result)) bool desk_sys_kit_configure_guest(desk_sys_kit *kit, uint32_t action_cap, uint32_t run_cap, uint32_t submit_cap);
__attribute__((warn_unused_result)) bool desk_sys_kit_config_club(desk_sys_kit *kit, uint32_t renew_s, uint32_t base_s, uint32_t max_s);
__attribute__((warn_unused_result)) bool desk_sys_kit_monitor_up(desk_sys_kit *kit, uint64_t session_num);
__attribute__((warn_unused_result)) bool desk_sys_kit_monitor_down(desk_sys_kit *kit, uint64_t session_num, uint8_t reason);
__attribute__((warn_unused_result)) bool desk_sys_kit_vm_event(desk_sys_kit *kit, uint64_t session_num, uint8_t kind);
__attribute__((warn_unused_result)) bool desk_sys_kit_clock_tick(desk_sys_kit *kit, uint32_t missed);
__attribute__((warn_unused_result)) bool desk_sys_kit_guest_clock_tick(desk_sys_kit *kit, uint32_t missed);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_club(desk_sys_kit *kit, uint16_t status, const char *body, bool as_blob);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_blob_bytes(desk_sys_kit *kit, uint16_t status, const void *body, uint32_t body_len);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_club_outcome(desk_sys_kit *kit, uint8_t outcome, uint16_t status);
__attribute__((warn_unused_result)) bool desk_sys_kit_answer_stage(desk_sys_kit *kit, uint8_t succeeded, uint8_t image_count, uint8_t reason);
__attribute__((warn_unused_result)) bool desk_sys_kit_journal_has(const desk_sys_kit *kit, const char *needle);
__attribute__((warn_unused_result)) bool desk_sys_kit_journal_has_bytes(const desk_sys_kit *kit, const void *needle, size_t nlen);

__attribute__((warn_unused_result)) const input_state *desk_sys_kit_input(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const screen_state *desk_sys_kit_screen(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const console_lock_state *desk_sys_kit_console(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const guest_gate_state *desk_sys_kit_gate(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const run_state *desk_sys_kit_run(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const page_run_state *desk_sys_kit_page_run(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const verify_state *desk_sys_kit_verify(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const evidence_state *desk_sys_kit_evidence(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const landmark_check_state *desk_sys_kit_landmark_check(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const site_rest_state *desk_sys_kit_site_rest(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const club_calls_state *desk_sys_kit_club_calls(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const content_bind_state *desk_sys_kit_content_bind(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const verify_client_state *desk_sys_kit_verify_client(const desk_sys_kit *kit);
__attribute__((warn_unused_result)) const outcall_calls *desk_sys_kit_outcall(const desk_sys_kit *kit);

#endif
