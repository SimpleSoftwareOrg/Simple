#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/line/linebook/linebook.h"
#include "lib/rt/evtest/evtest.h"

enum { KIND_IN = EV_SCOPE_KINDS, KIND_OUT, KIND_TAKEN, KIND_REFUSED, KIND_OPENED, AREA_BYTES = 65536, CONNECTION = 2, WINDOW = LINE_WAITING_MOST };

static evtest bench;
static linebook_state book;
static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char record[LINE_TEXT_BYTES + LINE_TEXT_MOST];
static const linebook_place *const place = &book.places[CONNECTION - 1];

static const ev_entry *const entries[] = {&line_in_entry, &line_out_entry, &line_taken_entry, &line_refused_entry,
                                          &line_opened_entry};
static const ev_catalog *const libraries[] = {&line_library};
static const ev_catalog catalog = {.name = "demo.talk", .scope = 1, .entries = entries, .entry_count = 5,
                                   .libraries = libraries, .library_count = 1};
static const ev_instance instance = {.module = &linebook_module, .state = &book, .state_bytes = sizeof book};
static const ev_subsystem subsystem = {.name = "talk", .catalog = &catalog, .instances = &instance, .instance_count = 1};

static bool begin(void) {
    const evtest_config config = {.system_name = "demo", .subsystem = &subsystem, .module = "line.linebook", .area = area,
                                  .area_bytes = sizeof area, .system_number = 1};
    memset(&book, 0, sizeof book);
    return evtest_open(&bench, &config, NULL) == EVTEST_OK;
}

static bool fold(uint16_t kind, const void *payload, uint32_t len) {
    const evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = 1};
    return evtest_fold(&bench, &event) == EVTEST_OK;
}

static bool line(uint16_t kind, uint64_t number, uint32_t length) {
    const line_text head = {.number = number, .connection = CONNECTION, .length = length};
    memcpy(record, &head, sizeof head);
    memset(record + sizeof head, (int)(number % 251u), length);
    return fold(kind, record, LINE_TEXT_BYTES + length);
}

static bool lines(uint64_t first, uint64_t last) {
    for (uint64_t number = first; number <= last; number++) {
        if (!line(KIND_OUT, number, 3)) return false;
    }
    return true;
}

static bool taken(uint64_t number) {
    const line_taken event = {.number = number, .connection = CONNECTION};
    return fold(KIND_TAKEN, &event, sizeof event);
}

static bool refused(uint64_t number, uint8_t reason) {
    const line_refused event = {.number = number, .connection = CONNECTION, .reason = reason};
    return fold(KIND_REFUSED, &event, sizeof event);
}

static bool opened(uint64_t heard) {
    const line_opened event = {.heard = heard, .connection = CONNECTION};
    return fold(KIND_OPENED, &event, sizeof event);
}

static void t_a_line_is_kept_whole_and_only_in_its_place(ctest_t *test) {
    const linebook_row *row;
    CHECK(test, begin());
    CHECK(test, line(KIND_IN, 1, 5));
    CHECK(test, line(KIND_OUT, 1, LINE_TEXT_MOST));
    CHECK_EQ_U64(test, place->came, 1);
    CHECK_EQ_U64(test, place->went, 1);
    row = linebook_row_of(place, 1);
    CHECK(test, row != NULL && row->length == LINE_TEXT_MOST);
    CHECK(test, row->text[0] == 1 && row->text[LINE_TEXT_MOST - 1] == 1);
    CHECK_EQ_U64(test, book.places[0].came + book.places[0].went + book.places[2].came + book.places[3].went, 0);
}

static void t_256_wait_and_the_next_is_refused(ctest_t *test) {
    CHECK(test, begin() && lines(1, WINDOW));
    CHECK_EQ_U64(test, place->refused, 0);
    CHECK(test, line(KIND_OUT, WINDOW + 1, 3));
    CHECK_EQ_U64(test, place->refused, LINE_REFUSED_FULL);
    CHECK_EQ_U64(test, place->went, WINDOW);
    CHECK_EQ_U64(test, linebook_row_of(place, 1)->text[0], 1);
    CHECK(test, line(KIND_OUT, WINDOW + 3, 3));
    CHECK_EQ_U64(test, place->refused, LINE_REFUSED_FULL);
    CHECK_EQ_U64(test, place->faults, 1);
    CHECK(test, refused(WINDOW + 1, LINE_REFUSED_FULL) && taken(1) && line(KIND_OUT, WINDOW + 1, 4));
    CHECK_EQ_U64(test, place->refused, 0);
    CHECK_EQ_U64(test, place->went, WINDOW + 1);
}

static void t_a_number_that_is_not_next_is_refused(ctest_t *test) {
    CHECK(test, begin() && line(KIND_OUT, 2, 3));
    CHECK_EQ_U64(test, place->refused, LINE_REFUSED_NUMBER);
    CHECK_EQ_U64(test, place->went, 0);
    CHECK(test, refused(1, LINE_REFUSED_NUMBER) && lines(1, 1) && lines(1, 1));
    CHECK_EQ_U64(test, place->refused, LINE_REFUSED_NUMBER);
    CHECK_EQ_U64(test, place->faults, 2);
}

static void t_only_the_last_256_can_be_read(ctest_t *test) {
    CHECK(test, begin() && lines(1, 3) && taken(3) && lines(4, WINDOW + 3));
    CHECK(test, linebook_row_of(place, WINDOW + 4) == NULL && linebook_row_of(&book.places[0], 0) == NULL);
    CHECK(test, linebook_row_of(place, 3) == NULL);
    CHECK(test, linebook_row_of(place, 4) != NULL && linebook_row_of(place, 4)->text[0] == 4);
    CHECK_EQ_U64(test, linebook_row_of(place, WINDOW + 3)->text[0], (WINDOW + 3) % 251);
}

static void t_what_is_above_heard_waits_again(ctest_t *test) {
    CHECK(test, begin() && lines(1, 5) && taken(4) && opened(5));
    CHECK_EQ_U64(test, place->taken, 4);
    CHECK_EQ_U64(test, place->opened, 1);
    CHECK(test, taken(5) && opened(3));
    CHECK_EQ_U64(test, place->taken, 3);
    CHECK(test, opened(0));
    CHECK_EQ_U64(test, place->taken, 0);
    CHECK_EQ_U64(test, place->opened, 3);
    CHECK_EQ_U64(test, place->went, 5);
    CHECK_EQ_U64(test, book.places[0].opened + book.places[2].opened, 0);
}

static void t_all_256_lines_can_wait_again(ctest_t *test) {
    CHECK(test, begin() && lines(1, WINDOW) && taken(WINDOW) && opened(0));
    CHECK_EQ_U64(test, place->taken, 0);
}

static void t_lines_that_are_gone_do_not_wait_again(ctest_t *test) {
    CHECK(test, begin() && lines(1, WINDOW) && taken(WINDOW));
    CHECK(test, lines(WINDOW + 1, 300) && taken(300) && opened(0));
    CHECK_EQ_U64(test, place->taken, 300 - WINDOW);
    CHECK(test, linebook_row_of(place, place->taken) == NULL);
    CHECK(test, linebook_row_of(place, place->taken + 1u) != NULL);
    CHECK(test, line(KIND_OUT, 301, 3));
    CHECK_EQ_U64(test, place->refused, LINE_REFUSED_FULL);
    CHECK_EQ_U64(test, place->went, 300);
}

CTEST_SUITE("linebook",
            {"a_line_is_kept_whole_and_only_in_its_place", t_a_line_is_kept_whole_and_only_in_its_place},
            {"256_wait_and_the_next_is_refused", t_256_wait_and_the_next_is_refused},
            {"a_number_that_is_not_next_is_refused", t_a_number_that_is_not_next_is_refused},
            {"only_the_last_256_can_be_read", t_only_the_last_256_can_be_read},
            {"what_is_above_heard_waits_again", t_what_is_above_heard_waits_again},
            {"all_256_lines_can_wait_again", t_all_256_lines_can_wait_again},
            {"lines_that_are_gone_do_not_wait_again", t_lines_that_are_gone_do_not_wait_again})
