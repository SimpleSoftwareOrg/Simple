#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"

enum {
    DESK_OLD_LOG_GROUP_BYTES = 131072,
    DESK_OLD_LOG_GUEST_ENTRIES = 42,
    DESK_OLD_LOG_WORK_ENTRIES = 75,
    DESK_OLD_LOG_INPUT_LATER_FOLDS = 5,
    DESK_OLD_LOG_OLD_INPUTS = 57,
    DESK_OLD_LOG_INPUTS = 60,
    DESK_OLD_LOG_OLD_OUTLETS = 48,
    DESK_OLD_LOG_OUTLETS = 51
};

static desk_root_kit old_log_kit;
static ev_catalog old_log_guest_catalog;
static ev_subsystem old_log_subsystems[2];
static ev_instance old_log_guest_instances[DESK_GUEST_INSTANCES];
static ev_selector old_log_input_selector;
static ev_module old_log_input_module;
static ev_kind_ref old_log_inputs[DESK_OLD_LOG_INPUTS];
static ev_kind_ref old_log_outlets[DESK_OLD_LOG_OUTLETS];
static ev_system old_log_system;
static const ev_system *old_log_systems[1];
static ev_application old_log_application;
static _Alignas(8) evplan_kind old_log_plan_kinds[DESK_APP_PLAN_KINDS];
static _Alignas(8) evplan_ref old_log_plan_refs[DESK_APP_PLAN_REFS];
static _Alignas(8) evplan_instance old_log_plan_instances[DESK_APP_PLAN_INSTANCES];
static evplan old_log_plan;
static _Alignas(8) unsigned char old_log_group[DESK_OLD_LOG_GROUP_BYTES + RAWFILE_COMMIT_BYTES];
static _Alignas(8) unsigned char old_log_windows[DESK_OLD_LOG_GROUP_BYTES];
static _Alignas(8) unsigned char old_log_body[RAWFILE_MAX_BODY_BYTES];
static evlink old_log_links;
static uint64_t old_log_event_seq;

static bool desk_old_log_ignore(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static void desk_old_log_fill_kinds(void) {
    static const ev_kind_ref later_inputs[DESK_OLD_LOG_INPUTS - DESK_OLD_LOG_OLD_INPUTS] = {
        {WORK_PAGE_PLAN_LOADED, &work_page_plan_loaded_entry}, {WORK_PAGE_ANSWERED, &pageread_done_entry},
        {WORK_SITE_LOOKING_SET, &work_site_looking_set_entry}};
    static const ev_kind_ref later_outlets[DESK_OLD_LOG_OUTLETS - DESK_OLD_LOG_OLD_OUTLETS] = {
        {WORK_FRAMECHECK_WANTED, &framecheck_wanted_entry}, {WORK_PAGE_ASKED, &work_page_asked_entry},
        {WORK_PAGE_STOPPED, &work_page_stopped_entry}};
    memcpy(old_log_inputs, desk_system.inputs, DESK_OLD_LOG_OLD_INPUTS * sizeof old_log_inputs[0]);
    memcpy(old_log_inputs + DESK_OLD_LOG_OLD_INPUTS, later_inputs, sizeof later_inputs);
    memcpy(old_log_outlets, desk_system.outlets, DESK_OLD_LOG_OLD_OUTLETS * sizeof old_log_outlets[0]);
    memcpy(old_log_outlets + DESK_OLD_LOG_OLD_OUTLETS, later_outlets, sizeof later_outlets);
}

static void desk_old_log_fill_guest(void) {
    old_log_guest_catalog = guest_catalog;
    old_log_guest_catalog.entry_count = DESK_OLD_LOG_GUEST_ENTRIES;
    old_log_input_selector = input_module.selectors[0];
    old_log_input_selector.fold_count -= DESK_OLD_LOG_INPUT_LATER_FOLDS;
    old_log_input_module = input_module;
    old_log_input_module.selectors = &old_log_input_selector;
    memcpy(old_log_guest_instances, desk_system.subsystems[0].instances, sizeof old_log_guest_instances);
    old_log_guest_instances[0].module = &old_log_input_module;
    old_log_subsystems[0] = desk_system.subsystems[0];
    old_log_subsystems[0].catalog = &old_log_guest_catalog;
    old_log_subsystems[0].instances = old_log_guest_instances;
}

static bool desk_old_log_build_old_system(void) {
    evplan_args args;
    evwire_report report;
    desk_old_log_fill_guest();
    old_log_subsystems[1] = desk_system.subsystems[1];
    desk_old_log_fill_kinds();
    old_log_system = desk_system;
    old_log_system.subsystems = old_log_subsystems;
    old_log_system.inputs = old_log_inputs;
    old_log_system.input_count = DESK_OLD_LOG_INPUTS;
    old_log_system.outlets = old_log_outlets;
    old_log_system.outlet_count = DESK_OLD_LOG_OUTLETS;
    old_log_systems[0] = &old_log_system;
    old_log_application = (ev_application){.name = "desk", .systems = old_log_systems, .system_count = 1u};
    args = (evplan_args){
        .application = &old_log_application, .mode = EVWIRE_STRICT,
        .tables = {.kinds = old_log_plan_kinds, .kind_cap = DESK_APP_PLAN_KINDS,
                   .refs = old_log_plan_refs, .ref_cap = DESK_APP_PLAN_REFS,
                   .instances = old_log_plan_instances, .instance_cap = DESK_APP_PLAN_INSTANCES},
    };
    return evplan_build(&old_log_plan, &args, &report) == EVPLAN_OK;
}

static bool desk_old_log_append_event(uint32_t *used, uint16_t kind, const void *payload, uint32_t len) {
    rawfile_event event = {.system = 1u, .origin = NULL,
                           .head = {.len = len, .kind = kind, .seq = old_log_event_seq,
                                    .time_us = INT64_C(1700000000000000)}};
    uint32_t size = rawfile_put_event(old_log_group + *used, DESK_OLD_LOG_GROUP_BYTES - *used, &event);
    if (size == 0u) return false;
    if (len > 0u) {
        memcpy(old_log_group + *used + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES, payload, len);
    }
    if (!rawfile_seal(old_log_group + *used, size)) return false;
    old_log_event_seq++;
    *used += size;
    return true;
}

static bool desk_old_log_write_open(rawfile *file) {
    evlink_args link_args = {.plan = &old_log_plan, .file = file, .windows = old_log_windows,
                             .window_bytes = sizeof old_log_windows, .replay = false};
    uint32_t body_bytes;
    uint32_t used;
    if (!evlink_init(&old_log_links, &link_args) || evlink_begin(&old_log_links) != EVLINK_OK) {
        return false;
    }
    body_bytes = evlink_body(&old_log_links, old_log_body, sizeof old_log_body);
    if (body_bytes == 0u) return false;
    used = rawfile_put_body(old_log_group, sizeof old_log_group, RAWFILE_OPEN,
                            (ev_bytes){old_log_body, body_bytes, 0u});
    return used != 0u && rawfile_commit(file, old_log_group, used, sizeof old_log_group) == RAWFILE_OK;
}

static bool desk_old_log_write_events(rawfile *file) {
    ev_started started = {.starts = 1u};
    guest_input_frame_set frame = {.width = 1280u, .height = 800u};
    guest_screen_size_set screen_size = {.width = 1280u, .height = 800u};
    guest_input_seed_set seed = {.seed = 42u};
    guest_input_caps_set caps = {.actions_per_run = 64u, .runs_per_day = 5u, .submits_per_site_per_day = 2u};
    guest_console_settings_set settings = {.probe_limit_ticks = 10u, .rest_ticks = 0u};
    guest_console_probed probe = {.probe_time_us = INT64_C(1700000000000000), .status = GUEST_CONSOLE_PROBE_FREE};
    guest_input_sent sent = {.request_id = 7u};
    uint32_t used = 0u;
    old_log_event_seq = 1u;
    memset(old_log_group, 0, sizeof old_log_group);
    if (!desk_old_log_append_event(&used, EV_KIND_STARTED, &started, sizeof started)) return false;
    if (!desk_old_log_append_event(&used, GUEST_INPUT_FRAME_SET, &frame, sizeof frame)) return false;
    if (!desk_old_log_append_event(&used, GUEST_SCREEN_SIZE_SET, &screen_size, sizeof screen_size)) return false;
    if (!desk_old_log_append_event(&used, GUEST_INPUT_SEED_SET, &seed, sizeof seed)) return false;
    if (!desk_old_log_append_event(&used, GUEST_INPUT_CAPS_SET, &caps, sizeof caps)) return false;
    if (!desk_old_log_append_event(&used, GUEST_CONSOLE_SETTINGS_SET, &settings, sizeof settings)) return false;
    if (!desk_old_log_append_event(&used, GUEST_CONSOLE_PROBED, &probe, sizeof probe)) return false;
    if (!desk_old_log_append_event(&used, GUEST_INPUT_SENT, &sent, sizeof sent)) return false;
    return rawfile_commit(file, old_log_group, used, sizeof old_log_group) == RAWFILE_OK;
}

static bool desk_old_log_write_file(void) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    rawfile_open_args args = {.files = simfs_port(&old_log_kit.data_fs),
                              .random = simrng_port(&old_log_kit.rng),
                              .name = core_str_from_cstr("events.raw"), .guard = &guard,
                              .group_max = DESK_OLD_LOG_GROUP_BYTES, .buffer = old_log_group,
                              .buffer_bytes = sizeof old_log_group,
                              .visit = desk_old_log_ignore, .context = NULL};
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return false;
    if (!desk_old_log_write_open(&file) || !desk_old_log_write_events(&file)) {
        rawfile_close(&file);
        return false;
    }
    rawfile_close(&file);
    return true;
}

static void desk_old_log_check_state(ctest_t *test) {
    uint32_t bytes = 0u;
    uint16_t input_sel = evreplay_selector(&old_log_kit.replay_mem.engine, 0u, "guest.input");
    uint16_t screen_sel = evreplay_selector(&old_log_kit.replay_mem.engine, 0u, "guest.screen");
    uint16_t console_sel = evreplay_selector(&old_log_kit.replay_mem.engine, 0u, "guest.console_lock");
    const input_state *input = evreplay_state(&old_log_kit.replay_mem.engine, 0u, input_sel, &bytes);
    const screen_state *screen = evreplay_state(&old_log_kit.replay_mem.engine, 0u, screen_sel, &bytes);
    const console_lock_state *console = evreplay_state(&old_log_kit.replay_mem.engine, 0u, console_sel, &bytes);
    CHECK(test, input != NULL && screen != NULL && console != NULL);
    if (input == NULL || screen == NULL || console == NULL) return;
    CHECK_EQ_U64(test, input->frame_width, 1280);
    CHECK_EQ_U64(test, input->frame_height, 800);
    CHECK_EQ_U64(test, input->actions_cap, 64);
    CHECK_EQ_U64(test, input->runs_cap, 5);
    CHECK_EQ_U64(test, input->submits_cap, 2);
    CHECK_EQ_U64(test, screen->display_width, 1280);
    CHECK_EQ_U64(test, screen->display_height, 800);
    CHECK_EQ_U64(test, screen->size_set, 1);
    CHECK_EQ_U64(test, console->settings_set, 1);
    CHECK_EQ_U64(test, console->probe_limit_ticks, 10);
    CHECK_EQ_U64(test, console->last_probe, GUEST_CONSOLE_PROBE_FREE);
}

static void t_desk_root_old_log_replays_to_same_state(ctest_t *test) {
    static evreplay_report report;
    CHECK_EQ_U64(test, DESK_OLD_LOG_GUEST_ENTRIES, 42);
    CHECK_EQ_U64(test, DESK_OLD_LOG_WORK_ENTRIES, 75);
    desk_kit_reset(&old_log_kit, 1800000000);
    CHECK(test, desk_old_log_build_old_system());
    CHECK(test, desk_old_log_write_file());
    CHECK_EQ_I64(test, desk_app_replay(simfs_port(&old_log_kit.data_fs), core_str_from_cstr("events.raw"),
                                       &old_log_kit.replay_mem, &report), EVREPLAY_SAME);
    desk_old_log_check_state(test);
}

CTEST_SUITE("desk_root_old_log",
            {"desk_root_old_log_replays_to_same_state", t_desk_root_old_log_replays_to_same_state})
