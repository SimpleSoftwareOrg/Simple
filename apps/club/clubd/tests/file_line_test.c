#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_room.h"
#include "apps/club/clubd/tests/form_kit.h"
#include "apps/club/clubd/tests/line_kit.h"
#include "apps/club/host/club_rooms.h"
#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"

enum { FILE_LINE_TEXT = 256, FILE_LINE_CALLS = 96, FILE_LINE_DECIMAL = 10, FILE_LINE_OLD_CALLS = 4 };

extern const rootapp_export simple_application;

static rootapp first;
static rootapp second;
static root_config next;
static char bar[LINE_KIT_MARK_BYTES];
static char later[LINE_KIT_MARK_BYTES];
static char of_second[LINE_KIT_MARK_BYTES];
static uint32_t articles;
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

static bool exchange_to(rootapp *into, size_t place) {
    if (!clubd_kit_stopped() || strcmp(form_kit_seat_in(into, &simple_application, place), "ready") != 0) return false;
    memset(club_host_rooms.page_rooms[1u - place].start, 0xA5, club_host_rooms.page_rooms[1u - place].bytes);
    next = into->config;
    clubd_kit_sim.job.config = &next;
    return hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

static bool other_page_touched(void) {
    char words[FILE_LINE_TEXT];
    const int written = snprintf(words, sizeof words, "\"action\":\"create\",\"title\":\"Article %u\",\"body\":\"Made up.\"", ++articles);
    return written > 0 && (size_t)written < sizeof words && keys_kit_call("caller01", "knowhow", words);
}

static uint32_t local_number(const char *mark) {
    return core_low_u32(strtoull(mark, NULL, FILE_LINE_DECIMAL));
}

static uint64_t epoch_of(const char *mark) {
    return strtoull(mark, NULL, FILE_LINE_DECIMAL) >> 32u;
}

static bool counted_past(const char *mark) {
    if (!line_kit_look("/bar", "page02", later)) return false;
    for (uint32_t call = 0; call < FILE_LINE_CALLS && local_number(later) <= local_number(mark); call++) {
        if (!other_page_touched() || !line_kit_look("/bar", "page02", later)) return false;
    }
    return local_number(later) > local_number(mark) && epoch_of(later) > epoch_of(mark);
}

static bool line_holds(const char *mark) {
    const int written = snprintf(hello, sizeof hello, "{\"held\":[{\"at\":\"/bar\",\"mark\":\"%s\"}]}", mark);
    return written > 0 && (size_t)written < sizeof hello && line_kit_say(hello) && line_kit_listen(LINE_KIT_WAIT_MS);
}

static bool is_changed_since(const char *mark) {
    return line_holds(mark) && line_kit_hears("\"changed\":[\"/bar\"]");
}

static bool is_same_since(const char *mark) {
    return line_holds(mark) && !line_kit_hears("changed") && !line_kit_hears("gone");
}

static bool phone_wakes_with(const char *mark) {
    return hello_with(mark) && line_kit_open("page02", hello) && line_kit_hears("\"changed\":[\"/bar\"]");
}

static bool high_mark_taken(char mark[LINE_KIT_MARK_BYTES]) {
    for (uint32_t call = 0; call < FILE_LINE_OLD_CALLS; call++) {
        if (!other_page_touched()) return false;
    }
    return line_kit_look("/bar", "page02", mark) && other_page_touched() && is_same_since(mark);
}

static bool old_mark_is_changed(void) {
    return exchange_to(&second, 1) && counted_past(bar) && phone_wakes_with(bar) && is_same_since(later);
}

static bool both_old_marks_are_changed(void) {
    return exchange_to(&first, 0) && counted_past(of_second) && local_number(later) > local_number(bar) && phone_wakes_with(bar) &&
           is_changed_since(of_second) && is_same_since(later);
}

static void t_a_mark_from_before_an_exchange_is_never_the_same(ctest_t *test) {
    CHECK(test, first_is_up());
    CHECK(test, high_mark_taken(bar));
    CHECK(test, old_mark_is_changed());
    CHECK(test, high_mark_taken(of_second));
    CHECK(test, both_old_marks_are_changed());
}

static void t_the_next_application_begins_with_marks_of_its_own(ctest_t *test) {
    CHECK(test, first_is_up());
    CHECK(test, exchange_to(&second, 1));
    CHECK(test, clubd_kit_sim.memory.pages.page->asks.context == club_host_rooms.page_rooms[1].start);
    CHECK(test, line_kit_open("page02", hello) && line_kit_hears("\"changed\":[\"/bar\"]"));
    CHECK(test, line_kit_look("/bar", "page02", later) && strcmp(later, bar) > 0);
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS) && !line_kit_hears("changed"));
}

CTEST_SUITE("file_line", {"the_application_of_a_file_answers_the_line_from_its_room", t_the_application_of_a_file_answers_the_line_from_its_room},
            {"the_next_application_begins_with_marks_of_its_own", t_the_next_application_begins_with_marks_of_its_own},
            {"a_mark_from_before_an_exchange_is_never_the_same", t_a_mark_from_before_an_exchange_is_never_the_same})
