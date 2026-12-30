#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "tools/evnames/evnames.h"
#include "tools/evnames/evnames_program.h"
#include "tools/evnames/made_names.h"
#include "tools/evnames/tests/evnames_kit.h"
#include "tools/evnames/tests/evnames_made.h"

static evnames_capture first;
static evnames_capture second;

static evnames_rc print_made(evnames_capture *capture, uint32_t places, uint32_t fail_at) {
    const evnames_request request = {&evnames_made, evnames_made_places, places, evnames_capture_write, capture};
    capture->used = 0;
    capture->writes = 0;
    capture->fail_at = fail_at;
    return evnames_print(&request);
}

static void t_the_made_catalogs_are_legal(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&evnames_made_till, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_check(&evnames_made_foreign, &report), EVCAT_OK);
    CHECK_EQ_I64(test, evcat_check(&evnames_made_hinge, &report), EVCAT_OK);
}

static void t_every_line_is_as_written_down(ctest_t *test) {
    CHECK_EQ_I64(test, print_made(&first, EVNAMES_MADE_PLACES, 0), EVNAMES_OK);
    CHECK_EQ_MEM(test, first.text, first.used, evnames_made_text, evnames_made_text_len);
}

static void t_the_same_build_prints_the_same_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, print_made(&first, EVNAMES_MADE_PLACES, 0), EVNAMES_OK);
    CHECK_EQ_I64(test, print_made(&second, EVNAMES_MADE_PLACES, 0), EVNAMES_OK);
    CHECK(test, first.used > 0);
    CHECK_EQ_MEM(test, first.text, first.used, second.text, second.used);
}

static void t_a_scope_without_a_folder_prints_nothing(ctest_t *test) {
    static const char *const missing[EVNAMES_MADE_PLACES] = {"rt", "shop.till", "shop.foreign", "door.hinge"};
    for (uint32_t places = 0; places < EVNAMES_MADE_PLACES; places++) {
        const evnames_request request = {&evnames_made, evnames_made_places, places, evnames_capture_write, &first};
        const ev_catalog *catalog = evnames_without_folder(&request);
        CHECK_EQ_STR(test, catalog == NULL ? "" : catalog->name, missing[places]);
        CHECK_EQ_I64(test, print_made(&first, places, 0), EVNAMES_NO_FOLDER);
        CHECK_EQ_U64(test, first.writes, 0);
    }
}

static void t_a_broken_output_stops(ctest_t *test) {
    CHECK_EQ_I64(test, print_made(&first, EVNAMES_MADE_PLACES, 1), EVNAMES_OUTPUT);
    CHECK_EQ_U64(test, first.writes, 1);
    CHECK_EQ_I64(test, print_made(&first, EVNAMES_MADE_PLACES, 100), EVNAMES_OUTPUT);
    CHECK_EQ_U64(test, first.writes, 100);
}

static void t_an_empty_application_has_one_line(ctest_t *test) {
    static const char line[] = "lakenames\t1\tnone\n";
    static const ev_application none = {.name = "none"};
    const evnames_request request = {&none, NULL, 0, evnames_capture_write, &first};
    memset(&first, 0, sizeof first);
    CHECK_EQ_I64(test, evnames_print(&request), EVNAMES_OK);
    CHECK_EQ_MEM(test, first.text, first.used, line, sizeof line - 1);
}

static void t_the_program_ends_with_three(ctest_t *test) {
    CHECK_EQ_I64(test, evnames_program(&evnames_made, evnames_made_places, EVNAMES_MADE_PLACES - 1), 3);
}

CTEST_SUITE("evnames",
            {"the_made_catalogs_are_legal", t_the_made_catalogs_are_legal},
            {"every_line_is_as_written_down", t_every_line_is_as_written_down},
            {"the_same_build_prints_the_same_bytes", t_the_same_build_prints_the_same_bytes},
            {"a_scope_without_a_folder_prints_nothing", t_a_scope_without_a_folder_prints_nothing},
            {"a_broken_output_stops", t_a_broken_output_stops},
            {"an_empty_application_has_one_line", t_an_empty_application_has_one_line},
            {"the_program_ends_with_three", t_the_program_ends_with_three})
