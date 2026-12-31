#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/tests/form_kit.h"
#include "apps/club/clubd/tests/line_kit.h"
#include "apps/club/host/club_rooms.h"
#include "ctest/ctest.h"

enum { FILE_LINE_TEXT = 256 };

extern const rootapp_export simple_application;

static rootapp first;
static rootapp second;
static root_config next;
static char bar[LINE_KIT_MARK_BYTES];
static char later[LINE_KIT_MARK_BYTES];
static char hello[FILE_LINE_TEXT];

static bool hello_with(const char *mark) {
    const int written = snprintf(hello, sizeof hello, "{\"v\":1,\"hello\":{\"mark\":\"%s\",\"held\":[{\"at\":\"/bar\",\"mark\":\"%s\"}]}}", mark, mark);
    return written > 0 && (size_t)written < sizeof hello;
}

static bool line_is_up(void) {
    return line_kit_look("/bar", "page02", bar) && hello_with(bar) && line_kit_open("page02", hello) && !line_kit_hears("changed");
}

static bool other_page_changed(void) {
    return keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Cloakroom\"") && line_kit_listen(LINE_KIT_WAIT_MS);
}

static void t_the_application_of_a_file_answers_the_line_from_its_room(ctest_t *test) {
    CHECK_EQ_STR(test, form_kit_seat(&first, &simple_application), "ready");
    CHECK(test, line_kit_start(&first.config, "PAGE_BLOCKS=on\n") && line_is_up());
    CHECK(test, clubd_kit_sim.memory.pages.page->line == &clubd_blocks_line);
    CHECK(test, clubd_kit_sim.memory.pages.page->asks.context == club_host_rooms.page_rooms[0].start);
    CHECK(test, other_page_changed() && !line_kit_hears("changed"));
}

static bool first_is_up(void) {
    return strcmp(form_kit_seat(&first, &simple_application), "ready") == 0 && line_kit_start(&first.config, "PAGE_BLOCKS=on\n") && line_is_up();
}

static bool next_is_seated(void) {
    if (!clubd_kit_stopped() || strcmp(form_kit_seat_in(&second, &simple_application, 1), "ready") != 0) return false;
    memset(club_host_rooms.page_rooms[0].start, 0xA5, club_host_rooms.page_rooms[0].bytes);
    next = second.config;
    clubd_kit_sim.job.config = &next;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

static void t_the_next_application_begins_with_marks_of_its_own(ctest_t *test) {
    CHECK(test, first_is_up());
    CHECK(test, next_is_seated());
    CHECK(test, clubd_kit_sim.memory.pages.page->asks.context == club_host_rooms.page_rooms[1].start);
    CHECK(test, line_kit_open("page02", hello) && line_kit_hears("\"changed\":[\"/bar\"]"));
    CHECK(test, line_kit_look("/bar", "page02", later) && strcmp(later, bar) > 0);
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS) && !line_kit_hears("changed"));
}

CTEST_SUITE("file_line", {"the_application_of_a_file_answers_the_line_from_its_room", t_the_application_of_a_file_answers_the_line_from_its_room},
            {"the_next_application_begins_with_marks_of_its_own", t_the_next_application_begins_with_marks_of_its_own})
