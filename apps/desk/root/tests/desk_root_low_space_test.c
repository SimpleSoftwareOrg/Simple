#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

enum { LOW_TURNS_MOST = 60, LOW_SECONDS = 90, LOW_SECOND_MS = 1000 };

static desk_root_kit low_kit;
static uint8_t low_at_next_answer;

static const char low_down[] = "\"button\":\"left\",\"down\":true";
static const char low_up[] = "\"button\":\"left\",\"down\":false";

static bool low_take_space(void) {
    return simfs_fault(&low_kit.data_fs, &(simfs_fault_t){.kind = SIMFS_FAULT_NO_SPACE, .arg = 0u});
}

static bool low_give_space(void) {
    return simfs_fault(&low_kit.data_fs, &(simfs_fault_t){.kind = SIMFS_FAULT_NONE});
}

static qmp_io_rc low_connect(void *context, core_str_t path) { return desk_kit_qmp_ops.connect(context, path); }

static qmp_io_rc low_send(void *context, const void *bytes, size_t len, size_t *sent) {
    return desk_kit_qmp_ops.send(context, bytes, len, sent);
}

static qmp_io_rc low_receive(void *context, char *line, size_t cap, size_t *len) {
    qmp_io_rc status = desk_kit_qmp_ops.recv_line(context, line, cap, len);
    if (low_at_next_answer != 0u && status == QMP_IO_OK) {
        low_at_next_answer = 0u;
        if (!low_take_space()) return QMP_IO_CLOSED;
    }
    return status;
}

static qmp_io_rc low_close(void *context) { return desk_kit_qmp_ops.close(context); }

static const qmp_port_ops low_qmp_ops = {
    .connect = low_connect, .send = low_send, .recv_line = low_receive, .close = low_close};

static bool low_open(void) {
    low_at_next_answer = 0u;
    desk_kit_reset(&low_kit, 1800000000);
    low_kit.world.qmp.ops = &low_qmp_ops;
    if (!desk_kit_start(&low_kit) || !desk_kit_configure_desk(&low_kit)) return false;
    desk_kit_bring_qmp_up(&low_kit);
    low_kit.auto_answer_landmark = 1u;
    return desk_kit_run_turns(&low_kit, 6u, 100u) && !desk_app_host_locked(&low_kit.app);
}

static const input_state *low_input(void) {
    return desk_app_selector_state(&low_kit.app, low_kit.app.sel_input, NULL);
}

static bool low_click(void) {
    guest_input_click_wanted click = {.pos_x = 400u, .pos_y = 300u, .button = GUEST_BTN_LEFT, .site_id = DESK_KIT_SITE_ID};
    return desk_app_enqueue_host(&low_kit.app, GUEST_INPUT_CLICK_WANTED, &click, sizeof click);
}

static bool low_until_space_is_gone(void) {
    low_at_next_answer = 1u;
    for (uint32_t turn = 0u; turn < LOW_TURNS_MOST && low_at_next_answer != 0u; turn++) {
        if (!desk_kit_run_turns(&low_kit, 1u, 1u)) return false;
    }
    return low_at_next_answer == 0u;
}

static void t_an_answer_from_before_a_long_time_without_space_ends_its_wait(ctest_t *test) {
    CHECK(test, low_open());
    CHECK(test, low_click() && low_until_space_is_gone());
    CHECK(test, desk_kit_run_turns(&low_kit, LOW_SECONDS, LOW_SECOND_MS));
    CHECK_EQ_U64(test, low_input()->active_kind, INPUT_ACTIVE_CLICK);
    CHECK(test, low_give_space());
    CHECK(test, desk_kit_run_turns(&low_kit, LOW_TURNS_MOST, 50u));
    CHECK_EQ_U64(test, low_input()->active_kind, INPUT_ACTIVE_IDLE);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&low_kit, low_down), 1u);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&low_kit, low_up), 1u);
}

static uint64_t low_visits(void) {
    return console_lock_connect_count(desk_app_selector_state(&low_kit.app, low_kit.app.sel_console, NULL));
}

static void t_a_person_who_came_while_there_was_no_space_is_in_the_log(ctest_t *test) {
    CHECK(test, low_open());
    uint64_t before = low_visits();
    CHECK(test, low_take_space() && desk_kit_run_turns(&low_kit, LOW_SECONDS, LOW_SECOND_MS));
    low_kit.lock_file_present = 1u;
    CHECK(test, desk_kit_run_turns(&low_kit, 4u, LOW_SECOND_MS));
    low_kit.lock_file_present = 0u;
    CHECK(test, desk_kit_run_turns(&low_kit, 4u, LOW_SECOND_MS));
    CHECK_EQ_U64(test, low_visits(), before);
    CHECK(test, low_give_space() && desk_kit_run_turns(&low_kit, LOW_TURNS_MOST, 50u));
    CHECK_EQ_U64(test, low_visits(), before + 1u);
    CHECK(test, !desk_app_host_locked(&low_kit.app));
}

static void t_settings_of_a_start_without_space_come_later(ctest_t *test) {
    evhost_space space;
    const screen_state *screen;
    CHECK(test, low_open() && evhost_space_read(&low_kit.app.host, &space));
    desk_kit_stop(&low_kit);
    desk_kit_reset(&low_kit, 1800000000);
    CHECK(test, simfs_fault(&low_kit.data_fs, &(simfs_fault_t){.kind = SIMFS_FAULT_NO_SPACE, .arg = space.push_mark - 1u}));
    CHECK(test, desk_kit_start(&low_kit) && desk_kit_run_turns(&low_kit, LOW_SECONDS, LOW_SECOND_MS));
    screen = desk_app_selector_state(&low_kit.app, low_kit.app.sel_screen, NULL);
    CHECK_EQ_U64(test, screen->size_set, 0u);
    CHECK(test, low_give_space() && desk_kit_run_turns(&low_kit, LOW_TURNS_MOST, 50u));
    screen = desk_app_selector_state(&low_kit.app, low_kit.app.sel_screen, NULL);
    CHECK_EQ_U64(test, screen->size_set, 1u);
}

static void t_a_report_that_finds_no_room_stops_the_worker(ctest_t *test) {
    static const guest_input_failed failed = {.request_id = 1u, .error_code = 1u};
    CHECK(test, low_open());
    CHECK(test, low_take_space() && desk_kit_run_turns(&low_kit, 1u, LOW_SECOND_MS));
    for (uint32_t count = low_kit.app.host_count; count < DESK_APP_QUEUE_CAP; count++) {
        desk_app_tell_host(&low_kit.app, GUEST_INPUT_FAILED, &failed, sizeof failed);
    }
    CHECK_EQ_I64(test, desk_app_turn(&low_kit.app), DESK_APP_E_LOW_SPACE);
    desk_app_tell_host(&low_kit.app, GUEST_INPUT_FAILED, &failed, sizeof failed);
    CHECK_EQ_I64(test, desk_app_turn(&low_kit.app), DESK_APP_E_HOST);
}

CTEST_SUITE("desk_root_low_space",
            {"an_answer_from_before_a_long_time_without_space_ends_its_wait",
             t_an_answer_from_before_a_long_time_without_space_ends_its_wait},
            {"a_person_who_came_while_there_was_no_space_is_in_the_log",
             t_a_person_who_came_while_there_was_no_space_is_in_the_log},
            {"settings_of_a_start_without_space_come_later", t_settings_of_a_start_without_space_come_later},
            {"a_report_that_finds_no_room_stops_the_worker", t_a_report_that_finds_no_room_stops_the_worker})
