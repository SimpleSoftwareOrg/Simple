#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { INIT_FILES = 9, INIT_SHELL = 4097 };

static pageserve pageserve_spare;
static pageserve_config setup;
static pageserve_file init_files[INIT_FILES];
static char init_names[INIT_FILES][4];
static unsigned char init_shell[INIT_SHELL];

static bool pageserve_setup_starts(void) {
    return pageserve_init(&pageserve_spare, &setup);
}

static void pageserve_a_whole_setup_starts(ctest_t *test) {
    setup = pageserve_kit_config();
    CHECK(test, pageserve_kit_start());
    CHECK(test, pageserve_setup_starts());
    CHECK(test, !pageserve_init(NULL, &setup));
    CHECK(test, !pageserve_init(&pageserve_spare, NULL));
}

static void pageserve_a_missing_port_does_not_start(ctest_t *test) {
    setup = pageserve_kit_config();
    setup.host = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.listener = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.mono.ops = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.sink.say = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.wall.ops = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.signin.keys = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.signin.site.token.audience = (core_str_t){NULL, 0};
    CHECK(test, !pageserve_setup_starts());
}

static void pageserve_without_a_port_it_sleeps(ctest_t *test) {
    drv port = pageserve_driver(&pageserve_spare);
    drv_turn turn = {.wait_ms = 10, .starts = 1, .accept = true};
    setup = pageserve_kit_config();
    CHECK(test, pageserve_kit_start());
    CHECK(test, pageserve_setup_starts());
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
    port.ops->turn(port.self, &turn);
    CHECK_EQ_U64(test, pageserve_spare.starts, 0);
}

static void pageserve_a_missing_answer_does_not_start(ctest_t *test) {
    setup = pageserve_kit_config();
    setup.asks.person = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.asks.begin = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.asks.step = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.asks.drop = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.asks.page_name = NULL;
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.asks.slowest_read = NULL;
    CHECK(test, pageserve_setup_starts());
}

static void pageserve_only_an_https_origin_starts(ctest_t *test) {
    static const char *const wrong[] = {"", "https://", "http://pages.example.org", "https://pages.example.org/", "https://a b"};
    setup = pageserve_kit_config();
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        setup.signin.site.origin = core_str_from_cstr(wrong[index]);
        CHECK(test, !pageserve_setup_starts());
    }
}

static void pageserve_the_shell_needs_the_place_of_the_mark(ctest_t *test) {
    setup = pageserve_kit_config();
    setup.shell = (pageserve_text){.bytes = (const unsigned char *)"<p>/app/", .len = 8};
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.files_mark = "00000000000";
    CHECK(test, !pageserve_setup_starts());
    setup = pageserve_kit_config();
    setup.files_mark = NULL;
    CHECK(test, !pageserve_setup_starts());
}

static void pageserve_the_shell_has_at_most_4096_bytes(ctest_t *test) {
    setup = pageserve_kit_config();
    memset(init_shell, '0', sizeof init_shell);
    setup.shell = (pageserve_text){.bytes = init_shell, .len = 4096};
    CHECK(test, pageserve_setup_starts());
    setup.shell.len = 4097;
    CHECK(test, !pageserve_setup_starts());
    setup.shell.len = 0;
    CHECK(test, !pageserve_setup_starts());
}

static void pageserve_files_are_one_to_eight(ctest_t *test) {
    setup = pageserve_kit_config();
    for (uint32_t index = 0; index < INIT_FILES; index++) {
        init_files[index] = setup.files[0];
        init_names[index][0] = (char)('a' + (char)index);
        init_files[index].name = init_names[index];
    }
    setup.files = init_files;
    setup.file_count = 8;
    CHECK(test, pageserve_setup_starts());
    setup.file_count = 9;
    CHECK(test, !pageserve_setup_starts());
    setup.file_count = 0;
    CHECK(test, !pageserve_setup_starts());
    setup.file_count = 2;
    init_files[1].name = init_names[0];
    CHECK(test, !pageserve_setup_starts());
}

static void pageserve_a_file_needs_a_plain_name_and_type(ctest_t *test) {
    setup = pageserve_kit_config();
    init_files[0] = setup.files[0];
    setup.files = init_files;
    setup.file_count = 1;
    init_files[0].name = "club/js";
    CHECK(test, !pageserve_setup_starts());
    init_files[0].name = "";
    CHECK(test, !pageserve_setup_starts());
    init_files[0].name = "club.js";
    init_files[0].type = "text/css\r\nX: 1";
    CHECK(test, !pageserve_setup_starts());
    init_files[0].type = "text/css";
    CHECK(test, pageserve_setup_starts());
    init_files[0].len = 0;
    CHECK(test, !pageserve_setup_starts());
}

static void pageserve_the_listener_has_a_backlog_of_16(ctest_t *test) {
    CHECK(test, pageserve_kit_start());
    CHECK_EQ_I64(test, pageserve_kit_backlog, 16);
}

CTEST_SUITE("pageserve_init",
            {"without_a_port_it_sleeps", pageserve_without_a_port_it_sleeps},
            {"a_whole_setup_starts", pageserve_a_whole_setup_starts},
            {"a_missing_port_does_not_start", pageserve_a_missing_port_does_not_start},
            {"a_missing_answer_does_not_start", pageserve_a_missing_answer_does_not_start},
            {"only_an_https_origin_starts", pageserve_only_an_https_origin_starts},
            {"the_shell_needs_the_place_of_the_mark", pageserve_the_shell_needs_the_place_of_the_mark},
            {"the_shell_has_at_most_4096_bytes", pageserve_the_shell_has_at_most_4096_bytes},
            {"files_are_one_to_eight", pageserve_files_are_one_to_eight},
            {"a_file_needs_a_plain_name_and_type", pageserve_a_file_needs_a_plain_name_and_type},
            {"the_listener_has_a_backlog_of_16", pageserve_the_listener_has_a_backlog_of_16})
