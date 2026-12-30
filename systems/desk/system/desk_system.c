#include "systems/desk/system/desk_system.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/guest/input/input.h"
#include "systems/desk/guest/screen/screen.h"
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

_Static_assert(sizeof(work_guest_move_wanted) == sizeof(guest_input_move_wanted), "move layout matches");
_Static_assert(sizeof(work_guest_click_wanted) == sizeof(guest_input_click_wanted), "click layout matches");
_Static_assert(sizeof(work_guest_type_wanted) == sizeof(guest_input_type_wanted), "type layout matches");
_Static_assert(sizeof(work_guest_key_wanted) == sizeof(guest_input_key_wanted), "key layout matches");
_Static_assert(sizeof(work_guest_screen_wanted) == sizeof(guest_screen_wanted), "screen wanted layout matches");
_Static_assert(sizeof(work_guest_input_refused) == sizeof(guest_input_refused), "input refused layout matches");
_Static_assert(sizeof(work_guest_screen_frame) == sizeof(guest_screen_frame), "screen frame layout matches");
_Static_assert(sizeof(work_guest_screen_refused) == sizeof(guest_screen_refused), "screen refused layout matches");
_Static_assert(sizeof(work_guest_console_locked) == sizeof(guest_console_locked), "console locked layout matches");

static input_state desk_input_state;
static screen_state desk_screen_state;
static console_lock_state desk_console_lock_state;
static guest_gate_state desk_guest_gate_state;
static run_state desk_run_state;
static page_run_state desk_page_run_state;
static verify_state desk_verify_state;
static evidence_state desk_evidence_state;
static site_rest_state desk_site_rest_state;
static landmark_check_state desk_landmark_check_state;
static club_calls_state desk_club_calls_state;
static outcall_state desk_outcall_state;
static content_bind_state desk_content_bind_state;
static verify_client_state desk_verify_client_state;

static const screen_state desk_screen_initial = {.console_locked = 1u};
static const guest_gate_state desk_guest_gate_initial = {.locked = 1u};
static const run_state desk_run_initial = {.console_locked = 1u};
static const verify_state desk_verify_initial = {.console_locked = 1u};
static const club_calls_state desk_club_calls_initial = {.console_locked = 1u, .monitor_down = 1u};
static const content_bind_state desk_content_bind_initial = {.console_locked = 1u, .monitor_down = 1u};
static const verify_client_state desk_verify_client_initial = {.codec = NULL};
static const outcall_state desk_outcall_initial = {.blobs = {.system = DESK_SYSTEM_NUMBER}};

static const ev_bind desk_run_binds[] = {
    {0, WORK_GUEST_CLICK_WANTED},
    {1, WORK_GUEST_TYPE_WANTED},
    {2, WORK_GUEST_KEY_WANTED},
    {3, WORK_GUEST_SCREEN_WANTED},
    {4, WORK_GUEST_INPUT_REFUSED},
    {5, WORK_GUEST_SCREEN_FRAME},
    {6, WORK_GUEST_SCREEN_REFUSED},
    {7, WORK_GUEST_CONSOLE_LOCKED},
    {8, GUEST_CONSOLE_UNLOCKED},
    {9, WORK_GUEST_MOVE_WANTED},
    {10, WORK_GUEST_INPUT_DONE},
    {11, WORK_GUEST_MONITOR_DOWN},
    {12, WORK_GUEST_VM_EVENT},
    {13, GUEST_MONITOR_UP},
    {14, WORK_CLOCK_TICK},
    {15, WORK_CLOCK_WAKE},
    {16, WORK_GUEST_BLOB_TYPE_WANTED},
};

static const ev_bind desk_verify_binds[] = {
    {0, WORK_GUEST_CLICK_WANTED},
    {1, WORK_GUEST_TYPE_WANTED},
    {2, WORK_GUEST_KEY_WANTED},
    {3, WORK_GUEST_SCREEN_WANTED},
    {4, WORK_GUEST_SCREEN_FRAME},
    {5, WORK_GUEST_CONSOLE_LOCKED},
    {6, GUEST_CONSOLE_UNLOCKED},
    {7, WORK_GUEST_MOVE_WANTED},
    {8, WORK_CLOCK_TICK},
    {9, WORK_CLOCK_WAKE},
};

static const ev_bind desk_evidence_binds[] = {
    {0, GUEST_SCREEN_FRAME},
    {1, WORK_CLOCK_TICK},
    {2, WORK_CLOCK_WAKE},
};

static const ev_bind desk_site_rest_binds[] = {
    {0, WORK_CLOCK_TICK},
};

static const ev_bind desk_club_calls_binds[] = {
    {0, WORK_CLOCK_TICK},
    {1, WORK_CLOCK_WAKE},
    {2, WORK_OUTCALL_WANT},
    {3, WORK_OUTCALL_GO},
    {4, WORK_OUTCALL_RESULT},
    {5, WORK_OUTCALL_DONE},
    {6, WORK_OUTCALL_REQUEST_HEADERS},
    {7, WORK_OUTCALL_ANSWERED_HEADERS},
    {8, GUEST_CONSOLE_UNLOCKED},
    {9, GUEST_MONITOR_UP},
    {10, GUEST_MONITOR_DOWN},
};

static const ev_bind desk_outcall_binds[] = {
    {0, WORK_OUTCALL_WANT},
    {1, WORK_OUTCALL_GO},
    {2, WORK_OUTCALL_RESULT},
    {3, WORK_OUTCALL_DONE},
    {4, WORK_CLOCK_TICK},
    {5, WORK_IO_BLOB_STORED},
    {6, WORK_CLOCK_WAKE},
};

static const ev_bind desk_landmark_check_binds[] = {
    {0, WORK_CLOCK_TICK},
    {1, WORK_CLOCK_WAKE},
    {2, GUEST_CONSOLE_UNLOCKED},
};

static const ev_bind desk_page_run_binds[] = {
    {0, WORK_GUEST_CONSOLE_LOCKED},
    {1, WORK_GUEST_MONITOR_DOWN},
    {2, WORK_GUEST_VM_EVENT},
    {3, WORK_CLOCK_TICK},
    {4, WORK_CLOCK_WAKE},
    {5, WORK_GUEST_INPUT_DONE},
    {6, WORK_GUEST_INPUT_REFUSED},
    {7, WORK_GUEST_KEY_WANTED},
    {8, WORK_GUEST_CLICK_WANTED},
};

static const ev_bind desk_verify_client_binds[] = {
    {0, GUEST_CONSOLE_UNLOCKED},
};

static const ev_instance desk_guest_instances[DESK_GUEST_INSTANCES] = {
    {.module = &input_module, .state = &desk_input_state, .state_bytes = sizeof desk_input_state},
    {.module = &screen_module, .state = &desk_screen_state, .initial = &desk_screen_initial,
     .state_bytes = sizeof desk_screen_state},
    {.module = &console_lock_module, .state = &desk_console_lock_state, .state_bytes = sizeof desk_console_lock_state},
    {.module = &guest_gate_module, .state = &desk_guest_gate_state, .initial = &desk_guest_gate_initial,
     .state_bytes = sizeof desk_guest_gate_state},
};

enum {
    DESK_WORK_RUN = 0,
    DESK_WORK_VERIFY,
    DESK_WORK_EVIDENCE,
    DESK_WORK_SITE_REST,
    DESK_WORK_CLUB_CALLS,
    DESK_WORK_OUTCALL,
    DESK_WORK_CONTENT_BIND,
    DESK_WORK_LANDMARK_CHECK,
    DESK_WORK_VERIFY_CLIENT,
    DESK_WORK_PAGE_RUN
};

static const ev_instance desk_work_instances[DESK_WORK_INSTANCES] = {
    [DESK_WORK_RUN] = {.module = &run_module, .state = &desk_run_state, .initial = &desk_run_initial,
     .state_bytes = sizeof desk_run_state,
     .binds = desk_run_binds, .bind_count = sizeof desk_run_binds / sizeof desk_run_binds[0]},
    [DESK_WORK_VERIFY] = {.module = &verify_module, .state = &desk_verify_state, .initial = &desk_verify_initial,
     .state_bytes = sizeof desk_verify_state,
     .binds = desk_verify_binds, .bind_count = sizeof desk_verify_binds / sizeof desk_verify_binds[0]},
    [DESK_WORK_EVIDENCE] = {.module = &evidence_module, .state = &desk_evidence_state, .state_bytes = sizeof desk_evidence_state,
     .binds = desk_evidence_binds, .bind_count = sizeof desk_evidence_binds / sizeof desk_evidence_binds[0]},
    [DESK_WORK_SITE_REST] = {.module = &site_rest_module, .state = &desk_site_rest_state, .state_bytes = sizeof desk_site_rest_state,
     .binds = desk_site_rest_binds, .bind_count = sizeof desk_site_rest_binds / sizeof desk_site_rest_binds[0]},
    [DESK_WORK_CLUB_CALLS] = {.module = &club_calls_module, .state = &desk_club_calls_state, .initial = &desk_club_calls_initial,
     .state_bytes = sizeof desk_club_calls_state,
     .binds = desk_club_calls_binds, .bind_count = sizeof desk_club_calls_binds / sizeof desk_club_calls_binds[0]},
    [DESK_WORK_OUTCALL] = {.module = &outcall_module, .state = &desk_outcall_state, .initial = &desk_outcall_initial,
     .state_bytes = sizeof desk_outcall_state,
     .binds = desk_outcall_binds, .bind_count = sizeof desk_outcall_binds / sizeof desk_outcall_binds[0]},
    [DESK_WORK_CONTENT_BIND] = {.module = &content_bind_module, .state = &desk_content_bind_state, .initial = &desk_content_bind_initial,
     .state_bytes = sizeof desk_content_bind_state,
     .binds = desk_club_calls_binds, .bind_count = sizeof desk_club_calls_binds / sizeof desk_club_calls_binds[0]},
    [DESK_WORK_LANDMARK_CHECK] = {.module = &landmark_check_module, .state = &desk_landmark_check_state,
     .state_bytes = sizeof desk_landmark_check_state,
     .binds = desk_landmark_check_binds, .bind_count = sizeof desk_landmark_check_binds / sizeof desk_landmark_check_binds[0]},
    [DESK_WORK_VERIFY_CLIENT] = {.module = &verify_client_module, .state = &desk_verify_client_state, .initial = &desk_verify_client_initial,
     .state_bytes = sizeof desk_verify_client_state,
     .binds = desk_verify_client_binds, .bind_count = sizeof desk_verify_client_binds / sizeof desk_verify_client_binds[0]},
    [DESK_WORK_PAGE_RUN] = {.module = &page_run_module, .state = &desk_page_run_state, .state_bytes = sizeof desk_page_run_state,
     .binds = desk_page_run_binds, .bind_count = sizeof desk_page_run_binds / sizeof desk_page_run_binds[0]},
};

static const ev_subsystem desk_subsystems[] = {
    {.name = "guest", .catalog = &guest_catalog, .instances = desk_guest_instances,
     .instance_count = DESK_GUEST_INSTANCES},
    {.name = "work", .catalog = &work_catalog, .instances = desk_work_instances,
     .instance_count = DESK_WORK_INSTANCES},
};

static const ev_kind_ref desk_inputs[DESK_INPUT_COUNT] = {
    {GUEST_INPUT_MOVE_WANTED, &guest_input_move_wanted_entry},
    {GUEST_INPUT_CLICK_WANTED, &guest_input_click_wanted_entry},
    {GUEST_INPUT_TYPE_WANTED, &guest_input_type_wanted_entry},
    {GUEST_INPUT_KEY_WANTED, &guest_input_key_wanted_entry},
    {GUEST_INPUT_SENT, &guest_input_sent_entry},
    {GUEST_INPUT_FAILED, &guest_input_failed_entry},
    {GUEST_INPUT_CAPS_SET, &guest_input_caps_set_entry},
    {GUEST_INPUT_SEED_SET, &guest_input_seed_set_entry},
    {GUEST_INPUT_FRAME_SET, &guest_input_frame_set_entry},
    {GUEST_INPUT_RUN_STARTED, &guest_input_run_started_entry},
    {GUEST_SCREEN_WANTED, &guest_screen_wanted_entry},
    {GUEST_SCREEN_CAPTURED, &guest_screen_captured_entry},
    {GUEST_SCREEN_FAILED, &guest_screen_failed_entry},
    {GUEST_SCREEN_SIZE_SET, &guest_screen_size_set_entry},
    {GUEST_CONSOLE_PROBED, &guest_console_probed_entry},
    {GUEST_CONSOLE_TICK, &guest_console_tick_entry},
    {GUEST_CONSOLE_SETTINGS_SET, &guest_console_settings_set_entry},
    {GUEST_CONSOLE_LANDMARK_SET, &guest_console_landmark_set_entry},
    {GUEST_CONSOLE_LANDMARK_CHECKED, &guest_console_landmark_checked_entry},
    {WORK_PLAYBOOK_LOADED, &work_playbook_loaded_entry},
    {WORK_READBACK_LOADED, &work_readback_loaded_entry},
    {WORK_STEP_CLASSES_SET, &work_step_classes_set_entry},
    {WORK_RETENTION_SET, &work_retention_set_entry},
    {WORK_SITE_REST_SET, &work_site_rest_set_entry},
    {WORK_SITE_HOURS_SET, &work_site_hours_set_entry},
    {WORK_RUN_WANTED, &work_run_wanted_entry},
    {WORK_TYPED_CONTENT, &work_typed_content_entry},
    {WORK_PREVIEW_FIELDS, &work_preview_fields_entry},
    {WORK_VERIFY_ANSWERED, &work_verify_answered_entry},
    {WORK_VERIFY_REPLIED, &work_verify_replied_entry},
    {WORK_VERIFY_USAGE, &work_verify_usage_entry},
    {WORK_READBACK_ADDRESS, &work_readback_address_entry},
    {WORK_SITE_CLEARED, &work_site_cleared_entry},
    {WORK_SITE_ENABLED_SET, &work_site_enabled_set_entry},
    {WORK_SITE_RESTED, &work_site_rested_entry},
    {WORK_TICK, &work_tick_entry},
    {WORK_GUEST_INPUT_REFUSED, &work_guest_input_refused_entry},
    {WORK_GUEST_SCREEN_FRAME, &work_guest_screen_frame_entry},
    {WORK_GUEST_SCREEN_REFUSED, &work_guest_screen_refused_entry},
    {WORK_GUEST_CONSOLE_LOCKED, &work_guest_console_locked_entry},
    {WORK_CLOCK_TICK, &clock_tick_entry},
    {WORK_IO_BLOB_STORED, &io_blob_stored_entry},
    {WORK_OUTCALL_ANSWERED, &outcall_answered_entry},
    {WORK_OUTCALL_ANSWERED_HEADERS, &outcall_answered_headers_entry},
    {WORK_OUTCALL_ANSWERED_BLOBS, &outcall_answered_blobs_entry},
    {WORK_CLUB_CONFIG_SET, &work_club_config_set_entry},
    {WORK_READBACK_WAIT_SET, &work_readback_wait_set_entry},
    {GUEST_MONITOR_UP, &guest_monitor_up_entry},
    {GUEST_MONITOR_DOWN, &guest_monitor_down_entry},
    {GUEST_VM_EVENT, &guest_vm_event_entry},
    {GUEST_CLOCK_TICK, &clock_tick_entry},
    {WORK_GUEST_INPUT_DONE, &work_guest_input_done_entry},
    {WORK_GUEST_MONITOR_DOWN, &work_guest_monitor_down_entry},
    {WORK_GUEST_VM_EVENT, &work_guest_vm_event_entry},
    {WORK_GUEST_LANDMARK_WANTED, &work_guest_landmark_wanted_entry},
    {WORK_VERIFY_TIMEOUT_SET, &work_verify_timeout_set_entry},
    {GUEST_INPUT_BLOB_TYPE_WANTED, &guest_input_blob_type_wanted_entry},
    {WORK_MEDIA_STAGED, &work_media_staged_entry},
    {WORK_MEDIA_DIR_SET, &work_media_dir_set_entry},
    {WORK_PLAYBOOK_MODS_SET, &work_playbook_mods_set_entry},
    {GUEST_GUESTMON_DONE, &guestmon_done_entry},
    {GUEST_GUESTMON_SHOT_DONE, &guestmon_shot_done_entry},
    {GUEST_GUESTMON_FAILED, &guestmon_failed_entry},
    {GUEST_GUESTMON_UP, &guestmon_up_entry},
    {GUEST_GUESTMON_DOWN, &guestmon_down_entry},
    {GUEST_GUESTMON_VM_EVENT, &guestmon_vm_event_entry},
    {GUEST_CONSOLELOCK_LOCKED, &consolelock_locked_entry},
    {GUEST_CONSOLELOCK_UNLOCKED, &consolelock_unlocked_entry},
    {WORK_FRAMECHECK_DONE, &framecheck_done_entry},
    {WORK_SCREEN_CHECKS_LOADED, &work_screen_checks_loaded_entry},
    {WORK_CONTROL_CHECKS_LOADED, &work_control_checks_loaded_entry},
    {WORK_PAGE_PLAN_LOADED, &work_page_plan_loaded_entry},
    {WORK_PAGE_ANSWERED, &pageread_done_entry},
    {WORK_SITE_LOOKING_SET, &work_site_looking_set_entry},
    {WORK_PAGE_RELEASED, &work_page_released_entry},
    {WORK_PAGE_LINK_WRITTEN, &work_page_link_written_entry},
    {GUEST_INPUT_END_WANTED, &guest_input_end_wanted_entry},
};

static const ev_kind_ref desk_outlets[DESK_OUTLET_COUNT] = {
    {GUEST_DRIVER_POINTER_MOVE, &guest_driver_pointer_move_entry},
    {GUEST_DRIVER_BUTTON, &guest_driver_button_entry},
    {GUEST_DRIVER_KEY, &guest_driver_key_entry},
    {GUEST_DRIVER_SCREEN_WANTED, &guest_driver_screen_wanted_entry},
    {GUEST_INPUT_REFUSED, &guest_input_refused_entry},
    {GUEST_SCREEN_FRAME, &guest_screen_frame_entry},
    {GUEST_SCREEN_REFUSED, &guest_screen_refused_entry},
    {GUEST_CONSOLE_LOCKED, &guest_console_locked_entry},
    {GUEST_CONSOLE_UNLOCKED, &guest_console_unlocked_entry},
    {GUEST_CONSOLE_LANDMARK_WANTED, &guest_console_landmark_wanted_entry},
    {GUEST_CONSOLE_STOP_REQUESTED, &guest_console_stop_requested_entry},
    {GUEST_INPUT_DONE, &guest_input_done_entry},
    {GUEST_MONITOR_DOWN, &guest_monitor_down_entry},
    {GUEST_VM_EVENT, &guest_vm_event_entry},
    {GUEST_CLOCK_WAKE, &clock_wake_entry},
    {WORK_GUEST_MOVE_WANTED, &work_guest_move_wanted_entry},
    {WORK_GUEST_CLICK_WANTED, &work_guest_click_wanted_entry},
    {WORK_GUEST_TYPE_WANTED, &work_guest_type_wanted_entry},
    {WORK_GUEST_KEY_WANTED, &work_guest_key_wanted_entry},
    {WORK_GUEST_SCREEN_WANTED, &work_guest_screen_wanted_entry},
    {WORK_RUN_STARTED, &work_run_started_entry},
    {WORK_VERIFY_ASKED, &work_verify_asked_entry},
    {WORK_PREVIEW_ASKED, &work_preview_asked_entry},
    {WORK_PREVIEW_ENDED, &work_preview_ended_entry},
    {WORK_GATE_OPENED, &work_gate_opened_entry},
    {WORK_GATE_REFUSED, &work_gate_refused_entry},
    {WORK_GATE_RESULT, &work_gate_result_entry},
    {WORK_RUN_ENDED, &work_run_ended_entry},
    {WORK_READBACK_STARTED, &work_readback_started_entry},
    {WORK_READBACK_ENDED, &work_readback_ended_entry},
    {WORK_FRAME_REMOVED, &work_frame_removed_entry},
    {WORK_PERSON_NEEDED, &work_person_needed_entry},
    {WORK_SITE_START_REFUSED, &work_site_start_refused_entry},
    {WORK_SITE_CLEAR_REFUSED, &work_site_clear_refused_entry},
    {WORK_RUN_STOP_DETAIL, &work_run_stop_detail_entry},
    {WORK_REJECTED, &work_rejected_entry},
    {WORK_OUTCALL_REQUEST, &outcall_request_entry},
    {WORK_OUTCALL_REQUEST_HEADERS, &outcall_request_headers_entry},
    {WORK_OUTCALL_REQUEST_BLOBS, &outcall_request_blobs_entry},
    {WORK_CLOCK_WAKE, &clock_wake_entry},
    {WORK_CLUB_JOB_CLAIMED, &work_club_job_claimed_entry},
    {WORK_CLUB_REPORT_QUEUED, &work_club_report_queued_entry},
    {WORK_CLUB_REPORT_DONE, &work_club_report_done_entry},
    {WORK_CLUB_CLAIM_DONE, &work_club_claim_done_entry},
    {GUEST_DRIVER_BLOB_KEY, &guest_driver_blob_key_entry},
    {WORK_GUEST_BLOB_TYPE_WANTED, &work_guest_blob_type_wanted_entry},
    {WORK_GUEST_LANDMARK_CHECKED, &work_guest_landmark_checked_entry},
    {WORK_CLUB_JOB_CONTENT, &work_club_job_content_entry},
    {WORK_CLUB_FAIL_DETAIL, &work_club_fail_detail_entry},
    {WORK_CONTENT_BOUND, &work_content_bound_entry},
    {WORK_MEDIA_STAGE_WANTED, &work_media_stage_wanted_entry},
    {GUEST_GUESTMON_POINTER_MOVE, &guestmon_pointer_move_entry},
    {GUEST_GUESTMON_BUTTON, &guestmon_button_entry},
    {GUEST_GUESTMON_KEY, &guestmon_key_entry},
    {GUEST_GUESTMON_RELEASE, &guestmon_release_entry},
    {GUEST_GUESTMON_SCREENDUMP, &guestmon_screendump_entry},
    {GUEST_GUESTMON_DONE, &guestmon_done_entry},
    {GUEST_GUESTMON_SHOT_DONE, &guestmon_shot_done_entry},
    {GUEST_GUESTMON_FAILED, &guestmon_failed_entry},
    {GUEST_GUESTMON_UP, &guestmon_up_entry},
    {GUEST_GUESTMON_DOWN, &guestmon_down_entry},
    {GUEST_GUESTMON_VM_EVENT, &guestmon_vm_event_entry},
    {GUEST_CONSOLELOCK_PROBE, &consolelock_probe_entry},
    {GUEST_CONSOLELOCK_LOCKED, &consolelock_locked_entry},
    {GUEST_CONSOLELOCK_UNLOCKED, &consolelock_unlocked_entry},
    {WORK_FRAMECHECK_WANTED, &framecheck_wanted_entry},
    {WORK_PAGE_ASKED, &work_page_asked_entry},
    {WORK_PAGE_STOPPED, &work_page_stopped_entry},
    {WORK_PAGE_RELEASE_WANTED, &work_page_release_wanted_entry},
    {WORK_PAGE_LINK_WANTED, &work_page_link_wanted_entry},
};

const ev_system desk_system = {
    .name = "desk",
    .subsystems = desk_subsystems,
    .subsystem_count = sizeof desk_subsystems / sizeof desk_subsystems[0],
    .foreign = NULL,
    .shared = NULL,
    .shared_count = 0,
    .inputs = desk_inputs,
    .input_count = DESK_INPUT_COUNT,
    .outlets = desk_outlets,
    .outlet_count = DESK_OUTLET_COUNT,
    .step_bytes = DESK_STEP_BYTES,
    .inbox_bytes = DESK_INBOX_BYTES,
    .inbox_inputs = DESK_INBOX_INPUTS,
};

bool desk_system_bind(desk_system_binding *binding, uint16_t system_number) {
    if (binding == NULL || system_number == 0u || system_number > EV_MAX_SYSTEMS) return false;
    binding->outcall_initial = desk_outcall_initial;
    binding->outcall_initial.blobs.system = system_number;
    for (uint32_t index = 0u; index < DESK_WORK_INSTANCES; index++) {
        binding->work_instances[index] = desk_work_instances[index];
    }
    binding->work_instances[DESK_WORK_OUTCALL].initial = &binding->outcall_initial;
    binding->subsystems[0] = desk_subsystems[0];
    binding->subsystems[1] = desk_subsystems[1];
    binding->subsystems[1].instances = binding->work_instances;
    binding->system = desk_system;
    binding->system.subsystems = binding->subsystems;
    return true;
}
