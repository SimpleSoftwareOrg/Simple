#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/uiline/tests/uiline_desk.h"

enum {
    SOON_MS = 200,
    PRESSES = 3000,
    VISITS = 100,
    BIG_PAD = 40000,
    BIG_PRESSES = 6,
    IN_TIME_MS = 9000,
    LONG_MS = 15000,
    DIGIT_BASE = 10
};

static char room[UILINEDESK_SCREEN_BYTES];

static bool runs(uint64_t millis) {
    return hostsim_run_for(&uilinedesk_sim, millis) == HOSTSIM_RUNNING;
}

static uint64_t come(void) {
    uint64_t person = 0;
    if (uiline_connect(&uilinedesk_line, uilinedesk_path, &person) != UILINE_OK) return 0;
    return runs(SOON_MS) ? person : 0;
}

static bool press(uint64_t person) {
    return uiline_write(&uilinedesk_line, person, "{\"n\":1}\n", 8) == UILINE_OK && runs(SOON_MS);
}

static uint64_t number_of(const uiline_text *text) {
    uint64_t number = 0;
    for (uint32_t index = 0; index < text->len; index++) {
        if (text->bytes[index] == 'x') break;
        number = number * DIGIT_BASE + (uint64_t)(text->bytes[index] - '0');
    }
    return number;
}

static uint64_t last_seen(uint64_t person) {
    uiline_text text = {.bytes = room, .cap = sizeof room};
    uint64_t seen = UINT64_MAX;
    while (uiline_take(&uilinedesk_line, person, &text) == UILINE_OK) seen = number_of(&text);
    return seen;
}

static uiline_rc after_lines(uint64_t person) {
    uiline_text text = {.bytes = room, .cap = sizeof room};
    (void)last_seen(person);
    return uiline_take(&uilinedesk_line, person, &text);
}

static void check_view(ctest_t *test, const uilinedesk_view *want) {
    const uilinedesk_view *view = uilinedesk_view_of();
    CHECK(test, view != NULL);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->count, want->count);
    CHECK_EQ_U64(test, view->opened, want->opened);
    CHECK_EQ_U64(test, view->closed, want->closed);
    CHECK_EQ_U64(test, view->last_reason, want->last_reason);
}

static void t_driver_serves(ctest_t *test) {
    uint64_t number = 1;
    uint64_t person;
    CHECK(test, uilinedesk_open(0, 5));
    person = come();
    CHECK_EQ_U64(test, last_seen(person), 0);
    while (number <= PRESSES && press(person) && last_seen(person) == number) number++;
    CHECK_EQ_U64(test, number, PRESSES + 1);
    check_view(test, &(uilinedesk_view){.count = PRESSES, .opened = 1});
}

static void t_visits(ctest_t *test) {
    CHECK(test, uilinedesk_open(0, 0));
    for (uint64_t visit = 0; visit < VISITS; visit++) {
        uint64_t person = come();
        CHECK_EQ_U64(test, last_seen(person), visit);
        CHECK(test, press(person));
        CHECK_EQ_I64(test, uiline_close(&uilinedesk_line, person), UILINE_OK);
        CHECK(test, runs(SOON_MS));
    }
    check_view(test, &(uilinedesk_view){.count = VISITS, .opened = VISITS, .closed = VISITS,
                                        .last_reason = UI_CLOSED_PEER_GONE});
}

static uint64_t stopped_person(void) {
    uint64_t person;
    if (!uilinedesk_open(BIG_PAD, 0)) return 0;
    person = come();
    if (uiline_stop(&uilinedesk_line, person, true) != UILINE_OK) return 0;
    for (uint32_t index = 0; index < BIG_PRESSES; index++) {
        if (!press(person)) return 0;
    }
    return person;
}

static void check_full(ctest_t *test, uint64_t person) {
    uiline_facts facts;
    CHECK(test, uiline_facts_of(&uilinedesk_line, person, &facts));
    CHECK_EQ_U64(test, facts.unread_by_person, UILINE_RING_BYTES);
    CHECK(test, facts.stopped && !facts.ended);
}

static void t_stopped_is_closed(ctest_t *test) {
    uint64_t person = stopped_person();
    CHECK(test, person != 0);
    CHECK(test, runs(IN_TIME_MS - BIG_PRESSES * SOON_MS));
    check_full(test, person);
    check_view(test, &(uilinedesk_view){.count = BIG_PRESSES, .opened = 1});
    CHECK(test, runs(LONG_MS - IN_TIME_MS));
    check_view(test, &(uilinedesk_view){.count = BIG_PRESSES, .opened = 1, .closed = 1,
                                        .last_reason = UI_CLOSED_STALLED_WRITE});
    CHECK_EQ_I64(test, uiline_stop(&uilinedesk_line, person, false), UILINE_OK);
    CHECK_EQ_I64(test, after_lines(person), UILINE_ENDED);
}

static void t_reads_in_time(ctest_t *test) {
    uint64_t person = stopped_person();
    CHECK(test, person != 0);
    CHECK(test, runs(IN_TIME_MS - BIG_PRESSES * SOON_MS));
    check_full(test, person);
    CHECK_EQ_I64(test, uiline_stop(&uilinedesk_line, person, false), UILINE_OK);
    for (uint32_t turn = 0; turn < 3; turn++) {
        (void)last_seen(person);
        CHECK(test, runs(SOON_MS));
    }
    CHECK(test, runs(LONG_MS));
    CHECK(test, press(person));
    CHECK_EQ_U64(test, last_seen(person), BIG_PRESSES + 1);
    check_view(test, &(uilinedesk_view){.count = BIG_PRESSES + 1, .opened = 1});
}

static void check_crashed(ctest_t *test, uint64_t person) {
    uint64_t late = 0;
    CHECK_EQ_I64(test, after_lines(person), UILINE_ENDED);
    CHECK_EQ_I64(test, uiline_write(&uilinedesk_line, person, "x\n", 2), UILINE_ENDED);
    CHECK_EQ_I64(test, uiline_connect(&uilinedesk_line, uilinedesk_path, &late), UILINE_REFUSED);
    CHECK(test, uiline_file_of(&uilinedesk_line, uilinedesk_path) != NULL);
    CHECK_EQ_I64(test, uiline_close(&uilinedesk_line, person), UILINE_OK);
}

static void t_crash_and_restart(ctest_t *test) {
    uint64_t persons[UILINE_CONNS];
    uint64_t again;
    CHECK(test, uilinedesk_open(0, 9));
    for (uint32_t index = 0; index < UILINE_CONNS; index++) persons[index] = come();
    CHECK(test, press(persons[0]) && press(persons[UILINE_CONNS - 1]));
    CHECK_EQ_U64(test, last_seen(persons[1]), 2);
    hostsim_crash(&uilinedesk_sim);
    CHECK(test, !hostsim_running(&uilinedesk_sim));
    for (uint32_t index = 0; index < UILINE_CONNS; index++) check_crashed(test, persons[index]);
    CHECK_EQ_U64(test, uiline_open(&uilinedesk_line), 0);
    CHECK_EQ_I64(test, uilinedesk_start(), HOSTSIM_RUNNING);
    again = come();
    CHECK_EQ_U64(test, last_seen(again), 2);
    CHECK(test, press(again));
    CHECK_EQ_U64(test, last_seen(again), 3);
}

static void t_stop_and_restart(ctest_t *test) {
    uint64_t person;
    CHECK(test, uilinedesk_open(0, 0));
    person = come();
    CHECK(test, press(person));
    CHECK_EQ_I64(test, hostsim_stop(&uilinedesk_sim), ROOT_EXIT_OK);
    check_crashed(test, person);
    CHECK_EQ_I64(test, uilinedesk_start(), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, last_seen(come()), 1);
}

CTEST_SUITE("uiline_driver",
            {"the_ui_driver_serves_this_socket", t_driver_serves},
            {"a_hundred_visits_are_served", t_visits},
            {"a_person_who_stops_reading_is_closed_by_the_driver", t_stopped_is_closed},
            {"a_person_who_reads_again_in_time_is_not_closed", t_reads_in_time},
            {"a_crash_ends_all_connections_and_a_restart_serves_again", t_crash_and_restart},
            {"a_stop_ends_the_connections_and_a_restart_serves_again", t_stop_and_restart})
