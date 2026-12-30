#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/screen/screen_press/client_fixture.h"
#include "systems/factory_work/screen/screen_press/tests/press_bench.h"

enum { CONN = 5, OTHER_LINES = 5, PRESSES = 3 };

static const char NAME_SUB[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"sub\",\"surfaceId\":\"skeleton\","
                               "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                               "\"context\":{}}}";
static const char SURFACE_OTHER[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"other\","
                                    "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                                    "\"context\":{}}}";
static const char FROM_TEXT[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"skeleton\","
                                "\"sourceComponentId\":\"count_text\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                                "\"context\":{}}}";
static const char WITH_DIGEST[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"skeleton\","
                                  "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\","
                                  "\"context\":{},\"metadata\":{\"extensions\":"
                                  "{\"org_simplesoftware_jui_digest\":\"00000000000000ff\"}}}}";

static const char *const OTHER[OTHER_LINES] = {NAME_SUB, SURFACE_OTHER, FROM_TEXT, "nope", "{}"};

static core_str_t client_line(void) {
    return (core_str_t){.ptr = (const char *)client_fixture, .len = client_fixture_len - 1u};
}

static bool counted(int64_t presses, uint64_t opened, uint64_t closed) {
    screen_count count;
    if (!press_bench_count(&count)) return false;
    return count.presses == presses && count.opened == opened && count.closed == closed;
}

static void t_client_line_is_one_press(ctest_t *test) {
    screen_pressed want = {.conn = CONN, .button = SCREEN_BUTTON_ADD};
    evtest_expect expect = {.kind = SCREEN_PRESSED, .len = sizeof want, .payload = &want};
    CHECK_EQ_U64(test, client_fixture[client_fixture_len - 1u], '\n');
    CHECK(test, screen_press_bench_open());
    CHECK_EQ_I64(test, press_bench_line(CONN, client_line()), EVTEST_OK);
    CHECK(test, evtest_only_output(press_bench_get(), &expect));
}

static void t_three_presses_count_three(ctest_t *test) {
    CHECK(test, screen_press_bench_open());
    for (uint32_t index = 0; index < PRESSES; index++) {
        CHECK_EQ_I64(test, press_bench_line(CONN, client_line()), EVTEST_OK);
    }
    CHECK(test, counted(PRESSES, 0, 0));
}

static void t_other_lines_are_not_presses(ctest_t *test) {
    CHECK(test, screen_press_bench_open());
    for (uint32_t index = 0; index < OTHER_LINES; index++) {
        CHECK_EQ_I64(test, press_bench_line(CONN, core_str_from_cstr(OTHER[index])), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(press_bench_get()), 0);
    }
    CHECK(test, counted(0, 0, 0));
}

static void t_jui_line_with_metadata_is_a_press(ctest_t *test) {
    CHECK(test, screen_press_bench_open());
    CHECK_EQ_I64(test, press_bench_line(CONN, core_str_from_cstr(WITH_DIGEST)), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(press_bench_get()), 1);
    CHECK(test, counted(1, 0, 0));
}

static void t_opened_and_closed_are_counted(ctest_t *test) {
    CHECK(test, screen_press_bench_open());
    CHECK_EQ_I64(test, press_bench_opened(CONN), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_closed(CONN), EVTEST_OK);
    CHECK(test, counted(0, 1, 1));
}

static void t_a_window_with_a_person_counts_as_opened(ctest_t *test) {
    CHECK(test, screen_press_bench_open());
    CHECK_EQ_I64(test, press_bench_viewer(CONN, 3), EVTEST_OK);
    CHECK(test, counted(0, 1, 0));
    CHECK_EQ_I64(test, press_bench_line(CONN, client_line()), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_closed(CONN), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_refold(), EVTEST_OK);
    CHECK(test, counted(1, 1, 1));
}

static void t_refold_keeps_the_count(ctest_t *test) {
    CHECK(test, screen_press_bench_open());
    CHECK_EQ_I64(test, press_bench_line(CONN, client_line()), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_line(CONN, client_line()), EVTEST_OK);
    CHECK_EQ_I64(test, press_bench_refold(), EVTEST_OK);
    CHECK(test, counted(2, 0, 0));
}

CTEST_SUITE("screen_press",
            {"client_line_is_one_press", t_client_line_is_one_press},
            {"three_presses_count_three", t_three_presses_count_three},
            {"other_lines_are_not_presses", t_other_lines_are_not_presses},
            {"jui_line_with_metadata_is_a_press", t_jui_line_with_metadata_is_a_press},
            {"opened_and_closed_are_counted", t_opened_and_closed_are_counted},
            {"a_window_with_a_person_counts_as_opened", t_a_window_with_a_person_counts_as_opened},
            {"refold_keeps_the_count", t_refold_keeps_the_count})
