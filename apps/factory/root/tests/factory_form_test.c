#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "apps/factory/root/tests/ui_tap.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_parts/run_parts.h"

enum { OPEN_AT = 10, PRESS_AT = 300, END_AT = 1200, RUN_MS = 2000, PRESS_BYTES = 1024, NEXT_PRESS = 100 };

typedef struct form_field {
    const char *path;
    const char *typed;
} form_field;

enum { FORM_FIELDS = 4, EVENT_HEAD_BYTES = 10, EVENT_END_BYTES = 2 };

static const char PRESS_HEAD[] = "{\"version\":\"1.0\",\"action\":{\"surfaceId\":\"run\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                                 "\"sourceComponentId\":\"";
static const char PRESS_END[] = "}}\n";
static const char PATH_HEAD[] = "{\"@path\":\"";
static const char PATH_END[] = "\"}";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static ui_tap tap;
static const ui_tap_world world = {.host = &sim_host, .twin = &twin};
static char press_room[PRESS_BYTES];

static bool set_up_factory(void) {
    hostsim_config given = {.root = &factory_root_config};
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock)) return false;
    return hostsim_serve_keys(&sim_host) == 1;
}

static bool start_two(void) {
    static char settings[PRESS_BYTES];
    ports_kfs_t files;
    core_buf_t lines;
    if (!set_up_factory()) return false;
    files = simfs_port(&sim_host.secret_fs);
    (void)core_buf_init(&lines, settings, sizeof settings);
    core_buf_put_str(&lines, core_str_from_cstr(sim_host.credentials));
    core_buf_put_str(&lines, core_str_from_cstr("FACTORY_RUNS_AT_ONCE=2\n"));
    if (files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){settings, core_buf_len(&lines)}, 0600) != PORTS_KFS_OK) return false;
    return hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static bool start_factory(void) {
    return set_up_factory() && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static core_str_t action_of(const char *button) {
    const run_screen_part *part = run_screen_part_at(0);
    for (uint32_t index = 0; part != NULL; part = run_screen_part_at(index)) {
        for (uint32_t prop = 0; strcmp(part->name, button) == 0 && prop < part->count; prop++) {
            if (strcmp(part->props[prop].key, "action") == 0) return core_str_from_cstr(part->props[prop].json);
        }
        index++;
    }
    return (core_str_t){.ptr = "", .len = 0};
}

static const char *typed_at(core_str_t path, const form_field *fields) {
    for (uint32_t index = 0; index < FORM_FIELDS; index++) {
        if (core_str_eq(path, core_str_from_cstr(fields[index].path))) return fields[index].typed;
    }
    return "no such field";
}

static core_str_t after(core_str_t text, size_t place) {
    return (core_str_t){.ptr = text.ptr + place, .len = text.len - place};
}

static void put_resolved(core_buf_t *into, core_str_t action, const form_field *fields) {
    size_t head = core_str_find(action, core_str_from_cstr(PATH_HEAD));
    while (head != CORE_NPOS) {
        core_str_t path = after(action, head + sizeof PATH_HEAD - 1u);
        size_t end = core_str_find(path, core_str_from_cstr(PATH_END));
        if (end == CORE_NPOS) return;
        core_buf_put_str(into, (core_str_t){.ptr = action.ptr, .len = head});
        core_buf_put_str(into, core_str_from_cstr("\""));
        core_buf_put_str(into, core_str_from_cstr(typed_at((core_str_t){.ptr = path.ptr, .len = end}, fields)));
        core_buf_put_str(into, core_str_from_cstr("\""));
        action = after(path, end + sizeof PATH_END - 1u);
        head = core_str_find(action, core_str_from_cstr(PATH_HEAD));
    }
    core_buf_put_str(into, action);
}

static core_str_t press_of(const char *button, const form_field *fields) {
    core_str_t action = action_of(button);
    size_t frame = EVENT_HEAD_BYTES + EVENT_END_BYTES;
    core_buf_t press;
    (void)core_buf_init(&press, press_room, sizeof press_room);
    if (action.len <= frame) return core_buf_str(&press);
    core_buf_put_str(&press, core_str_from_cstr(PRESS_HEAD));
    core_buf_put_str(&press, core_str_from_cstr(button));
    core_buf_put_str(&press, core_str_from_cstr("\","));
    put_resolved(&press, (core_str_t){.ptr = action.ptr + EVENT_HEAD_BYTES, .len = action.len - frame}, fields);
    core_buf_put_str(&press, core_str_from_cstr(PRESS_END));
    return core_buf_str(&press);
}

static bool pressed(const char *button, const form_field *fields) {
    uint64_t now = hostsim_now(&sim_host);
    core_str_t press = press_of(button, fields);
    uint32_t client = hostsim_unix_client_at(&twin, now + OPEN_AT, NULL, 0);
    (void)hostsim_unix_client_more(&twin, client, now + PRESS_AT, (hostsim_unix_span){press.ptr, (uint32_t)press.len});
    (void)hostsim_unix_client_end(&twin, client, now + END_AT);
    ui_tap_open(&tap, client);
    return ui_tap_run(&world, &tap, 1, RUN_MS);
}

static bool started_with(uint32_t issue, uint32_t wall_limit_ms, uint16_t step_limit) {
    uint32_t bytes = 0;
    const run_ledger_book *book = hostsim_state(&sim_host, FACTORY_TASK, "run.ledger", &bytes);
    const run_ledger_row *row = book != NULL && bytes == sizeof *book ? run_ledger_newest(book) : NULL;
    if (row == NULL) return false;
    return row->issue == issue && row->wall_limit_ms == wall_limit_ms && row->step_limit == step_limit;
}

static bool pressed_at_once(const char *first, const char *then, const form_field *fields) {
    static char kept[PRESS_BYTES];
    uint64_t now = hostsim_now(&sim_host);
    core_str_t press = press_of(first, fields);
    uint32_t client = hostsim_unix_client_at(&twin, now + OPEN_AT, NULL, 0);
    memcpy(kept, press.ptr, press.len);
    (void)hostsim_unix_client_more(&twin, client, now + PRESS_AT, (hostsim_unix_span){kept, (uint32_t)press.len});
    press = press_of(then, fields);
    (void)hostsim_unix_client_more(&twin, client, now + PRESS_AT + NEXT_PRESS, (hostsim_unix_span){press.ptr, (uint32_t)press.len});
    (void)hostsim_unix_client_end(&twin, client, now + END_AT);
    ui_tap_open(&tap, client);
    return ui_tap_run(&world, &tap, 1, RUN_MS);
}

static void t_start_in_the_list_is_held_right_after_the_card_changed(ctest_t *test) {
    static const form_field fields[FORM_FIELDS] = {{"/issue", "576"}, {"/minutes", ""}, {"/steps", ""}, {"id", "577"}};
    CHECK(test, start_two());
    CHECK(test, pressed_at_once("run_start", "issue_start", fields));
    CHECK(test, started_with(576u, 3600000u, 150u));
    CHECK(test, core_str_find(ui_tap_text(&tap), core_str_from_cstr("the page had just changed. Press again")) != CORE_NPOS);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_start_in_the_form_is_not_held_after_the_card_changed(ctest_t *test) {
    static const form_field fields[FORM_FIELDS] = {{"/issue", "577"}, {"/minutes", ""}, {"/steps", ""}, {"id", "576"}};
    CHECK(test, start_two());
    CHECK(test, pressed_at_once("issue_start", "run_start", fields));
    CHECK(test, started_with(577u, 3600000u, 150u));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_start_in_the_list_takes_the_limits_of_the_form(ctest_t *test) {
    static const form_field fields[FORM_FIELDS] = {{"/issue", "999"}, {"/minutes", "30"}, {"/steps", "200"}, {"id", "576"}};
    CHECK(test, start_factory());
    CHECK(test, pressed("issue_start", fields));
    CHECK(test, started_with(576u, 1800000u, 200u));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_start_in_the_form_takes_its_limits(ctest_t *test) {
    static const form_field fields[FORM_FIELDS] = {{"/issue", "576"}, {"/minutes", "1"}, {"/steps", "500"}, {"id", "999"}};
    CHECK(test, start_factory());
    CHECK(test, pressed("run_start", fields));
    CHECK(test, started_with(576u, 60000u, 500u));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_empty_fields_give_the_defaults_the_form_names(ctest_t *test) {
    static const form_field fields[FORM_FIELDS] = {{"/issue", "576"}, {"/minutes", ""}, {"/steps", ""}, {"id", "577"}};
    CHECK(test, start_factory());
    CHECK(test, pressed("run_start", fields));
    CHECK(test, started_with(576u, 3600000u, 150u));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK(test, start_factory());
    CHECK(test, pressed("issue_start", fields));
    CHECK(test, started_with(577u, 3600000u, 150u));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_a_limit_over_the_most_starts_nothing(ctest_t *test) {
    static const form_field fields[FORM_FIELDS] = {{"/issue", "576"}, {"/minutes", "60"}, {"/steps", "501"}, {"id", "576"}};
    CHECK(test, start_factory());
    CHECK(test, pressed("issue_start", fields));
    CHECK(test, !started_with(576u, 3600000u, 501u) && !started_with(576u, 3600000u, 150u));
    CHECK(test, core_str_find(ui_tap_text(&tap), core_str_from_cstr("steps from 1 to 500")) != CORE_NPOS);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_form",
            {"start_in_the_list_is_held_right_after_the_card_changed", t_start_in_the_list_is_held_right_after_the_card_changed},
            {"start_in_the_form_is_not_held_after_the_card_changed", t_start_in_the_form_is_not_held_after_the_card_changed},
            {"start_in_the_list_takes_the_limits_of_the_form", t_start_in_the_list_takes_the_limits_of_the_form},
            {"start_in_the_form_takes_its_limits", t_start_in_the_form_takes_its_limits},
            {"empty_fields_give_the_defaults_the_form_names", t_empty_fields_give_the_defaults_the_form_names},
            {"a_limit_over_the_most_starts_nothing", t_a_limit_over_the_most_starts_nothing})
