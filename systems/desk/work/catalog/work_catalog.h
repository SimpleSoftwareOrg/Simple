#ifndef SYSTEMS_DESK_WORK_CATALOG_WORK_CATALOG_H
#define SYSTEMS_DESK_WORK_CATALOG_WORK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/catalog_bridge/catalog_bridge.h"
#include "systems/desk/work/catalog_page/catalog_page.h"
#include "systems/desk/work/catalog_page/catalog_yes.h"
#include "systems/desk/work/catalog_records/catalog_records.h"
#include "systems/desk/work/catalog_club/catalog_club.h"
#include "systems/desk/work/catalog/work_content.h"
#include "systems/desk/work/catalog/work_control.h"
#include "systems/desk/work/catalog/work_keys.h"
#include "systems/desk/work/catalog/work_screen.h"

enum {
    WORK_SCOPE = 2, WORK_PLAYBOOK_LOADED = WORK_SCOPE * EV_SCOPE_KINDS + 0, WORK_RUN_WANTED = WORK_SCOPE * EV_SCOPE_KINDS + 1,
    WORK_RUN_STARTED = WORK_SCOPE * EV_SCOPE_KINDS + 2, WORK_STEP_STARTED = WORK_SCOPE * EV_SCOPE_KINDS + 3,
    WORK_STEP_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 4, WORK_VERIFY_ASKED = WORK_SCOPE * EV_SCOPE_KINDS + 5,
    WORK_VERIFY_ANSWERED = WORK_SCOPE * EV_SCOPE_KINDS + 6, WORK_GATE_OPENED = WORK_SCOPE * EV_SCOPE_KINDS + 7,
    WORK_GATE_REFUSED = WORK_SCOPE * EV_SCOPE_KINDS + 8, WORK_RUN_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 9, WORK_REJECTED = WORK_SCOPE * EV_SCOPE_KINDS + 10,
    WORK_TICK = WORK_SCOPE * EV_SCOPE_KINDS + 11,
    WORK_TYPED_CONTENT = WORK_SCOPE * EV_SCOPE_KINDS + 12, WORK_PREVIEW_FIELDS = WORK_SCOPE * EV_SCOPE_KINDS + 13,
    WORK_PREVIEW_ASKED = WORK_SCOPE * EV_SCOPE_KINDS + 14, WORK_PREVIEW_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 15,
    WORK_GATE_RESULT = WORK_SCOPE * EV_SCOPE_KINDS + 16, WORK_READBACK_LOADED = WORK_SCOPE * EV_SCOPE_KINDS + 17,
    WORK_READBACK_STARTED = WORK_SCOPE * EV_SCOPE_KINDS + 18, WORK_READBACK_ADDRESS = WORK_SCOPE * EV_SCOPE_KINDS + 19,
    WORK_READBACK_ENDED = WORK_SCOPE * EV_SCOPE_KINDS + 20, WORK_STEP_CLASSES_SET = WORK_SCOPE * EV_SCOPE_KINDS + 21,
    WORK_RETENTION_SET = WORK_SCOPE * EV_SCOPE_KINDS + 22, WORK_FRAME_REMOVED = WORK_SCOPE * EV_SCOPE_KINDS + 23,
    WORK_VERIFY_USAGE = WORK_SCOPE * EV_SCOPE_KINDS + 24, WORK_SITE_REST_SET = WORK_SCOPE * EV_SCOPE_KINDS + 25,
    WORK_SITE_HOURS_SET = WORK_SCOPE * EV_SCOPE_KINDS + 26, WORK_SITE_CLEARED = WORK_SCOPE * EV_SCOPE_KINDS + 27,
    WORK_SITE_CLEAR_REFUSED = WORK_SCOPE * EV_SCOPE_KINDS + 28, WORK_PERSON_NEEDED = WORK_SCOPE * EV_SCOPE_KINDS + 29,
    WORK_SITE_START_REFUSED = WORK_SCOPE * EV_SCOPE_KINDS + 30,
    WORK_SITE_ENABLED_SET = WORK_SCOPE * EV_SCOPE_KINDS + 73,
    WORK_SITE_RESTED = WORK_SCOPE * EV_SCOPE_KINDS + 74
};

enum {
    WORK_ENTRIES = 103,
    WORK_WARN_REST_DEFAULT_S = 86400, WORK_WARN_REST_MIN_S = 3600, WORK_WARN_REST_MAX_S = 2592000,
    WORK_WARN_REST_WINDOW_S = 604800, WORK_REST_CAP_MINUTES = 43200,
    WORK_OTHER_REST_DEFAULT_S = 0, WORK_OTHER_REST_MAX_S = 2592000, WORK_RUN_GAP_DEFAULT_S = 1800, WORK_RUN_GAP_MAX_S = 86400,
    WORK_UTC_MIN_MAX = 1439
};

enum {
    WORK_SITE_REST_SET_BYTES = 24, WORK_SITE_HOURS_SET_BYTES = 16, WORK_SITE_CLEARED_BYTES = 48,
    WORK_SITE_CLEAR_REFUSED_BYTES = 48, WORK_PERSON_NEEDED_BYTES = 48, WORK_SITE_START_REFUSED_BYTES = 56,
    WORK_SITE_ENABLED_SET_BYTES = 48, WORK_SITE_RESTED_BYTES = 56
};

enum {
    WORK_START_ALLOWED = 0, WORK_START_WAITS_PERSON = 1, WORK_START_RESTING = 2,
    WORK_START_OUTSIDE_HOURS = 3, WORK_START_TOO_SOON = 4, WORK_START_OTHER_ACTIVE = 5,
    WORK_START_DISABLED = 6, WORK_START_REFUSE_MAX = 6,
    WORK_CLEAR_REFUSE_UNKNOWN_SITE = 1, WORK_CLEAR_REFUSE_NOTHING_OPEN = 2,
    WORK_CLEAR_REFUSE_BAD_PERSON = 3, WORK_CLEAR_REFUSE_BAD_REASON = 4, WORK_CLEAR_REFUSE_MAX = 4
};

typedef struct work_site_rest_set {
    uint32_t warning_rest_s; uint32_t other_rest_s; uint32_t run_gap_s; uint8_t reserved[12];
} work_site_rest_set;

typedef struct work_site_hours_set {
    uint16_t start_min_utc; uint16_t end_min_utc; uint8_t enabled; uint8_t reserved[11];
} work_site_hours_set;

typedef struct work_site_cleared {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t cleared_time_us; uint32_t person_id; uint8_t stop_reason; uint8_t reserved[3];
} work_site_cleared;

typedef struct work_site_clear_refused {
    uint8_t site_key[WORK_HASH_BYTES]; uint32_t person_id; uint8_t reason; uint8_t stop_reason; uint8_t reserved[10];
} work_site_clear_refused;

typedef struct work_person_needed {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t rest_until_us; uint32_t run_id; uint8_t stop_reason; uint8_t reserved[3];
} work_person_needed;

typedef struct work_site_start_refused {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t until_us; uint32_t run_id; uint8_t reason; uint8_t stop_reason; uint8_t reserved[10];
} work_site_start_refused;

typedef struct work_site_enabled_set {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t changed_time_us; uint32_t person_id; uint8_t enabled; uint8_t reserved[3];
} work_site_enabled_set;

typedef struct work_site_rested {
    uint8_t site_key[WORK_HASH_BYTES]; int64_t rest_until_us; int64_t requested_time_us; uint32_t person_id; uint8_t reserved[4];
} work_site_rested;

extern const ev_entry work_playbook_loaded_entry;
extern const ev_entry work_run_wanted_entry; extern const ev_entry work_run_started_entry;
extern const ev_entry work_step_started_entry; extern const ev_entry work_step_ended_entry;
extern const ev_entry work_verify_asked_entry; extern const ev_entry work_verify_answered_entry;
extern const ev_entry work_gate_opened_entry;
extern const ev_entry work_gate_refused_entry;
extern const ev_entry work_run_ended_entry;
extern const ev_entry work_tick_entry; extern const ev_entry work_rejected_entry;
extern const ev_entry work_page_plan_loaded_entry; extern const ev_entry work_page_run_started_entry;
extern const ev_entry work_page_moved_entry; extern const ev_entry work_page_asked_entry; extern const ev_entry work_page_stopped_entry;
extern const ev_entry work_site_looking_set_entry;
extern const ev_entry work_readback_wait_set_entry;
extern const ev_entry work_run_stop_wanted_entry;
extern const ev_entry work_club_config_set_entry;
extern const ev_entry work_club_job_claimed_entry;
extern const ev_entry work_club_report_queued_entry;
extern const ev_entry work_club_report_done_entry;
extern const ev_entry work_club_claim_done_entry;
extern const ev_entry work_page_release_wanted_entry; extern const ev_entry work_page_released_entry;
extern const ev_entry work_page_link_wanted_entry; extern const ev_entry work_page_link_written_entry;
extern const ev_entry work_run_yes_set_entry; extern const ev_entry work_yes_wanted_entry; extern const ev_entry work_yes_answered_entry;
extern const ev_entry work_club_way_set_entry; extern const ev_entry work_club_terms_entry; extern const ev_entry work_club_question_entry; extern const ev_entry work_club_answer_entry;
extern const ev_entry work_typed_content_entry;
extern const ev_entry work_preview_fields_entry;
extern const ev_entry work_preview_asked_entry;
extern const ev_entry work_preview_ended_entry;
extern const ev_entry work_gate_result_entry;
extern const ev_entry work_readback_loaded_entry;
extern const ev_entry work_readback_started_entry;
extern const ev_entry work_readback_address_entry;
extern const ev_entry work_readback_ended_entry;
extern const ev_entry work_step_classes_set_entry;
extern const ev_entry work_retention_set_entry;
extern const ev_entry work_frame_removed_entry;
extern const ev_entry work_verify_usage_entry;
extern const ev_entry work_site_rest_set_entry;
extern const ev_entry work_site_hours_set_entry;
extern const ev_entry work_site_cleared_entry;
extern const ev_entry work_site_clear_refused_entry;
extern const ev_entry work_person_needed_entry;
extern const ev_entry work_site_start_refused_entry;
extern const ev_entry work_site_enabled_set_entry;
extern const ev_entry work_site_rested_entry;
extern const ev_entry work_guest_click_wanted_entry;
extern const ev_entry work_guest_type_wanted_entry;
extern const ev_entry work_guest_key_wanted_entry;
extern const ev_entry work_guest_screen_wanted_entry;
extern const ev_entry work_guest_input_refused_entry;
extern const ev_entry work_guest_screen_frame_entry;
extern const ev_entry work_guest_screen_refused_entry;
extern const ev_entry work_guest_console_locked_entry;
extern const ev_entry work_guest_move_wanted_entry;
extern const ev_entry work_guest_input_done_entry;
extern const ev_entry work_guest_monitor_down_entry;
extern const ev_entry work_guest_vm_event_entry;
extern const ev_entry work_guest_landmark_wanted_entry;
extern const ev_entry work_guest_landmark_checked_entry;
extern const ev_entry work_site_start_allowed_entry;
extern const ev_entry work_typed_fields_entry;
extern const ev_entry work_run_stop_detail_entry;
extern const ev_entry work_verify_replied_entry;
extern const ev_entry work_verify_timeout_set_entry;
extern const ev_catalog work_catalog;

#endif
