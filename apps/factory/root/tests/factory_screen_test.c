#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/first/tests/first_golden.h"
#include "apps/factory/root/factory_root.h"
#include "apps/factory/root/factory_stream.h"
#include "apps/factory/root/tests/procs_twin.h"
#include "apps/factory/root/tests/ui_tap.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "systems/factory_work/run/run_screen/tests/look_golden.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"

enum {
    RUN_MS = 2000,
    LATE_MS = 1000,
    FIRST_AT = 10,
    SECOND_AT = 20,
    PRESS_GAP = 300,
    END_AT = 1200,
    SHORT_END = 600,
    PRESSES = 3,
    TEN = 10,
    WANT_BYTES = 32768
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
static const char RUN_IDLE[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":{\"issue\":\"\",\"minutes\":\"\",\"steps\":\"\","
    "\"again\":{},\"nav\":{\"route\":\"read\",\"stack\":[]},\"active\":false,\"stopping\":false,\"asking\":false,"
    "\"run\":\"\",\"phase\":\"\",\"time\":\"\",\"facts\":\"\",\"spent\":\"\",\"why\":\"\",\"answer\":\"\""
    ",\"listing\":\"No run yet: choose an issue and press Start. The open issues could not be read: a program could not start. Open issues: 0"
    " listed.\",\"issues\":[],\"result\":\"\",\"pull\":\"\",\"files\":[]"
    ",\"earlier\":[],\"other\":[],\"stop\":\"Stop\",\"card\":[],\"patch\":{},\"free\":\"\",\"disk\":{}}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/stop\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/publish\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/discard\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/retry\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/patch\",\"value\":false}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/can/said\",\"value\":false}}\n";
static const char DIGITS[] = "0123456789";
static const char PRESS[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"skeleton\","
                            "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                            "\"context\":{}}}\n";

static const char DISKS[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"disks\",\"surfaceId\":\"run\","
                            "\"sourceComponentId\":\"run_disks\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                            "\"context\":{}}}\n";

static hostsim sim_host;
static hostsim_unix twin;
static simproc procs_world;
static ui_tap taps[2];
static const ui_tap_world world = {.host = &sim_host, .twin = &twin};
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

static void want_page(void) {
    static const char old_child[] = "\"child\":\"run_page\"";
    static const char end[] = "]}}\n";
    core_str_t first = core_str_from_cstr(look_golden_first);
    core_str_t fifth = core_str_from_cstr(look_golden_fifth);
    size_t place = core_str_find(first, core_str_from_cstr(old_child));
    size_t past = place + sizeof old_child - 1u;
    if (place == CORE_NPOS || fifth.len < sizeof end) return;
    core_buf_put(&want, first.ptr, place);
    core_buf_put_str(&want, core_str_from_cstr("\"child\":\"first_tabs\""));
    core_buf_put(&want, first.ptr + past, first.len - past);
    core_buf_put_str(&want, core_str_from_cstr(look_golden_second));
    core_buf_put_str(&want, core_str_from_cstr(look_golden_third));
    core_buf_put_str(&want, core_str_from_cstr(look_golden_fourth));
    core_buf_put(&want, fifth.ptr, fifth.len - (sizeof end - 1u));
    core_buf_put_str(&want, core_str_from_cstr(first_golden_empty));
}

static void want_full(uint32_t count) {
    core_buf_put_str(&want, core_str_from_cstr(CREATE));
    core_buf_put_str(&want, core_str_from_cstr(COMPONENTS));
    put_count(FULL_DATA, count, FULL_END);
    core_buf_put_str(&want, core_str_from_cstr(look_golden_open));
    core_buf_put_str(&want, core_str_from_cstr(RUN_IDLE));
    core_buf_put_str(&want, core_str_from_cstr(first_golden_data));
    want_page();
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

static void expect_answer(ctest_t *test, const ui_tap *tap) {
    core_str_t bytes = core_buf_str(&want);
    CHECK_EQ_MEM(test, tap->bytes, tap->len, bytes.ptr, bytes.len);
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
    CHECK(test, start_screen());
    ui_tap_open(&taps[0], client_pressing(hostsim_now(&sim_host), FIRST_AT, PRESSES));
    CHECK(test, ui_tap_run(&world, taps, 1, RUN_MS));
    want_full(0);
    want_diff(1);
    want_diff(2);
    want_diff(3);
    expect_answer(test, &taps[0]);
    CHECK(test, counted(PRESSES, 1, 1));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, pressed_in_file(), PRESSES);
}

static void t_restart_keeps_three(ctest_t *test) {
    CHECK(test, start_screen());
    ui_tap_open(&taps[0], client_pressing(hostsim_now(&sim_host), FIRST_AT, PRESSES));
    CHECK(test, ui_tap_run(&world, taps, 1, RUN_MS));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK(test, replays_same());
    CHECK_EQ_U64(test, pressed_in_file(), PRESSES);
    hostsim_unix_crash(&twin);
    CHECK_EQ_I64(test, hostsim_start(&sim_host), HOSTSIM_RUNNING);
    ui_tap_open(&taps[0], late_client());
    CHECK(test, ui_tap_run(&world, taps, 1, LATE_MS));
    want_full(PRESSES);
    expect_answer(test, &taps[0]);
    CHECK(test, counted(PRESSES, 2, 2));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_two_clients_see_every_change(ctest_t *test) {
    uint64_t begin;
    CHECK(test, start_screen());
    begin = hostsim_now(&sim_host);
    ui_tap_open(&taps[0], client_pressing(begin, FIRST_AT, 2));
    ui_tap_open(&taps[1], client_pressing(begin, SECOND_AT, 0));
    CHECK(test, ui_tap_run(&world, taps, 2, RUN_MS));
    want_full(0);
    want_diff(1);
    want_diff(2);
    expect_answer(test, &taps[0]);
    expect_answer(test, &taps[1]);
    CHECK(test, counted(2, 2, 2));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
}

static void t_the_button_opens_the_disk_page(ctest_t *test) {
    static const char *const parts[] = {"\"run_title\",\"run_disks\"]", "\"path\":\"/disk\",\"value\":{\"state\":\"The disk watch is ", "[\"disk_card\"]"};
    uint64_t begin;
    uint32_t client;
    CHECK(test, start_screen());
    begin = hostsim_now(&sim_host);
    client = hostsim_unix_client_at(&twin, begin + FIRST_AT, NULL, 0);
    (void)hostsim_unix_client_more(&twin, client, begin + PRESS_GAP, (hostsim_unix_span){DISKS, sizeof DISKS - 1u});
    (void)hostsim_unix_client_end(&twin, client, begin + END_AT);
    ui_tap_open(&taps[0], client);
    CHECK(test, ui_tap_run(&world, taps, 1, RUN_MS));
    CHECK(test, ui_tap_follows(&taps[0], parts, sizeof parts / sizeof parts[0]));
    CHECK_EQ_I64(test, hostsim_stop(&sim_host), ROOT_EXIT_OK);
    CHECK(test, replays_same());
}

CTEST_SUITE("factory_screen",
            {"the_button_opens_the_disk_page", t_the_button_opens_the_disk_page},
            {"three_presses_reach_the_client", t_three_presses_reach_the_client},
            {"restart_keeps_three", t_restart_keeps_three},
            {"two_clients_see_every_change", t_two_clients_see_every_change})
