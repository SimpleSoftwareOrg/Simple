#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum {
    RUN_MS = 2000,
    LATE_MS = 1000,
    FIRST_AT = 10,
    SECOND_AT = 20,
    PRESS_GAP = 300,
    END_AT = 1200,
    SHORT_END = 300,
    PRESSES = 3,
    TEN = 10,
    WANT_BYTES = 8192
};

static const char CREATE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"skeleton\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n";
static const char COMPONENTS[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"skeleton\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"count_text\",\"add_button\"]},"
    "{\"id\":\"count_text\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"Count: ${/count}\"}}},"
    "{\"id\":\"add_button\",\"component\":\"Button\",\"child\":\"add_label\","
    "\"action\":{\"event\":{\"name\":\"add\"}}},"
    "{\"id\":\"add_label\",\"component\":\"Text\",\"text\":\"Add\"}]}}\n";
static const char FULL_DATA[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"value\":{\"count\":";
static const char FULL_END[] = "}}}\n";
static const char DIFF_DATA[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"skeleton\",\"path\":\"/count\",\"value\":";
static const char DIFF_END[] = "}}\n";
static const char RUN_CREATE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"run\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n";
static const char RUN_COMPONENTS[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"run\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"run_title\",\"run_status\",\"run_start\",\"run_stop\","
    "\"run_log\"]},"
    "{\"id\":\"run_title\",\"component\":\"Text\",\"text\":\"Run\"},"
    "{\"id\":\"run_status\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"Status: ${/status}\"}}},"
    "{\"id\":\"run_start\",\"component\":\"Button\",\"child\":\"run_start_label\","
    "\"action\":{\"event\":{\"name\":\"start\"}},\"juiBusy\":{\"@path\":\"/starting\"},"
    "\"@checks\":[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},"
    "\"message\":\"Already running\"}]},"
    "{\"id\":\"run_start_label\",\"component\":\"Text\",\"text\":\"Start\"},"
    "{\"id\":\"run_stop\",\"component\":\"Button\",\"child\":\"run_stop_label\","
    "\"action\":{\"event\":{\"name\":\"stop\"}},\"juiBusy\":{\"@path\":\"/stopping\"},"
    "\"@checks\":[{\"condition\":{\"@path\":\"/active\"},\"message\":\"Not running\"}]},"
    "{\"id\":\"run_stop_label\",\"component\":\"Text\",\"text\":\"Stop\"},"
    "{\"id\":\"run_log\",\"component\":\"LogView\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.log.v1\","
    "\"label\":\"Output\",\"maxLines\":40,\"weight\":1}]}}\n";
static const char RUN_IDLE[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":"
    "{\"active\":false,\"starting\":false,\"stopping\":false,\"status\":\"idle\"}}}\n";
static const char DIGITS[] = "0123456789";
static const char PRESS[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"skeleton\","
                            "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                            "\"context\":{}}}\n";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static char want_room[WANT_BYTES];
static core_buf_t want;

static bool start_screen(void) {
    hostsim_config given = {.root = &factory_root_config};
    (void)core_buf_init(&want, want_room, sizeof want_room);
    if (!factory_drivers_ready() || !hostsim_init(&sim_host, &given)) return false;
    hostsim_unix_init_clock(&twin, &sim_host.clock);
    factory_stream_use(hostsim_unix_table(), &twin);
    if (!procs_twin_use(&procs_world, &sim_host.clock)) return false;
    return hostsim_serve_keys(&sim_host) == 1 && hostsim_start(&sim_host) == HOSTSIM_RUNNING;
}

static void put_count(const char *head, uint32_t count, const char *end) {
    const char digit[2] = {DIGITS[count % TEN], 0};
    core_buf_put_str(&want, core_str_from_cstr(head));
    core_buf_put_str(&want, core_str_from_cstr(digit));
    core_buf_put_str(&want, core_str_from_cstr(end));
}

static void want_full(uint32_t count) {
    core_buf_put_str(&want, core_str_from_cstr(CREATE));
    core_buf_put_str(&want, core_str_from_cstr(COMPONENTS));
    put_count(FULL_DATA, count, FULL_END);
    core_buf_put_str(&want, core_str_from_cstr(RUN_CREATE));
    core_buf_put_str(&want, core_str_from_cstr(RUN_COMPONENTS));
    core_buf_put_str(&want, core_str_from_cstr(RUN_IDLE));
}

static void want_diff(uint32_t count) {
    put_count(DIFF_DATA, count, DIFF_END);
}

static uint32_t client_pressing(uint64_t begin, uint64_t opens_at, uint32_t presses) {
    uint32_t client = hostsim_unix_client_at(&twin, begin + opens_at, NULL, 0);
    for (uint32_t index = 1; index <= presses; index++) {
        (void)hostsim_unix_client_more(&twin, client, begin + PRESS_GAP * index,
                                       (hostsim_unix_span){PRESS, sizeof PRESS - 1u});
    }
    (void)hostsim_unix_client_end(&twin, client, begin + END_AT);
    return client;
}

static uint32_t late_client(void) {
    uint64_t now = hostsim_now(&sim_host);
    uint32_t client = hostsim_unix_client_at(&twin, now + FIRST_AT, NULL, 0);
    (void)hostsim_unix_client_end(&twin, client, now + SHORT_END);
    return client;
}

static void expect_answer(ctest_t *test, uint32_t client) {
    const hostsim_unix_client *got = hostsim_unix_client_of(&twin, client);
    core_str_t bytes = core_buf_str(&want);
    CHECK(test, got != NULL);
    if (got == NULL) return;
    CHECK_EQ_MEM(test, got->answer, got->answer_len, bytes.ptr, bytes.len);
}

static bool counted(int64_t presses, uint64_t opened, uint64_t closed) {
    uint32_t bytes = 0;
    const screen_count *count = hostsim_state(&sim_host, FACTORY_TASK, "screen.count", &bytes);
    if (count == NULL || bytes != sizeof *count) return false;
    return count->presses == presses && count->opened == opened && count->closed == closed;
}

static bool count_pressed(void *context, const rawfile_record *record) {
    uint32_t *seen = context;
    bool stored = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    if (stored && record->head.kind == SCREEN_PRESSED) (*seen)++;
    return true;
}

static uint32_t pressed_in_file(void) {
    uint32_t pressed = 0;
    if (hostsim_records(&sim_host, count_pressed, &pressed) != RAWFILE_OK) return UINT32_MAX;
    return pressed;
}

static bool replays_same(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    return hostsim_replay(&sim_host, &report) == EVREPLAY_SAME;
}

static void t_three_presses_reach_the_client(ctest_t *test) {
    uint32_t client;
    CHECK(test, start_screen());
    client = client_pressing(hostsim_now(&sim_host), FIRST_AT, PRESSES);
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, RUN_MS), HOSTSIM_RUNNING);
    want_full(0);
    want_diff(1);
    want_diff(2);
    want_diff(3);
    expect_answer(test, client);
    CHECK(test, counted(PRESSES, 1, 1));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, pressed_in_file(), PRESSES);
}

static void t_restart_keeps_three(ctest_t *test) {
    uint32_t client;
    CHECK(test, start_screen());
    (void)client_pressing(hostsim_now(&sim_host), FIRST_AT, PRESSES);
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK(test, replays_same());
    CHECK_EQ_U64(test, pressed_in_file(), PRESSES);
    hostsim_unix_crash(&twin);
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    client = late_client();
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, LATE_MS), HOSTSIM_RUNNING);
    want_full(PRESSES);
    expect_answer(test, client);
    CHECK(test, counted(PRESSES, 2, 2));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_two_clients_see_every_change(ctest_t *test) {
    uint64_t begin;
    uint32_t first;
    uint32_t second;
    CHECK(test, start_screen());
    begin = hostsim_now(&sim_host);
    first = client_pressing(begin, FIRST_AT, 2);
    second = client_pressing(begin, SECOND_AT, 0);
    CHECK_EQ_I64(test, hostsim_run_for(&sim_host, RUN_MS), HOSTSIM_RUNNING);
    want_full(0);
    want_diff(1);
    want_diff(2);
    expect_answer(test, first);
    expect_answer(test, second);
    CHECK(test, counted(2, 2, 2));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

CTEST_SUITE("factory_screen",
            {"three_presses_reach_the_client", t_three_presses_reach_the_client},
            {"restart_keeps_three", t_restart_keeps_three},
            {"two_clients_see_every_change", t_two_clients_see_every_change})
