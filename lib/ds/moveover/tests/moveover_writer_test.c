#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moveover/moveover.h"
#include "lib/ds/moveover/tests/moveover_kit.h"

static uint32_t quiet(const moveover *book, moveover_part part, uint32_t today) {
    return moveover_look(book, part, today).quiet_days;
}

static void only(ctest_t *test, const moveover *book, moveover_pen wanted) {
    for (moveover_who who = MOVEOVER_OLD_WAY; who <= MOVEOVER_NOBODY; who++) {
        for (uint32_t number = 0; number <= 6; number++) {
            bool writes = who == wanted.who && number == wanted.number;
            CHECK(test, moveover_may_write(book, MOVEOVER_RUNS, &(moveover_pen){who, number}) == writes);
        }
    }
}

static void t_the_code_does_not_move_before_the_landing_order(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 107, 3});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_TICKETS, 101, 107, 3});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_CODE, 101, 107, 3});
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_CODE, 107), MOVEOVER_PART_BEFORE);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_TICKETS, 107), MOVEOVER_PART_BEFORE);
    CHECK_EQ_U64(test, moveover_look(&book, MOVEOVER_CODE, 107).waits_for, MOVEOVER_RUNS);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 107), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_TICKETS, 107), MOVEOVER_APPLIED);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_CODE, 107), MOVEOVER_PART_BEFORE);
    CHECK_EQ_U64(test, moveover_look(&book, MOVEOVER_CODE, 107).waits_for, MOVEOVER_LANDING);
    CHECK(test, !moveover_look(&book, MOVEOVER_CODE, 107).may_move);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 101, 107, 20});
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_LANDING, 107), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_CODE, 107), MOVEOVER_APPLIED);
}

static void back_from_tickets(ctest_t *test, moveover *book) {
    moveover_kit_all(test, book);
    CHECK_EQ_U64(test, moveover_kit_back(book, MOVEOVER_TICKETS), MOVEOVER_APPLIED);
}

static void t_going_back_needs_nothing(ctest_t *test) {
    moveover book = {0};
    back_from_tickets(test, &book);
    moveover_kit_writes(test, &book, MOVEOVER_RUNS, (moveover_pen){MOVEOVER_NEW_WAY, 1});
    CHECK_EQ_U64(test, quiet(&book, MOVEOVER_RUNS, 107), 7);
    for (moveover_part part = MOVEOVER_TICKETS; part <= MOVEOVER_CODE; part++) {
        moveover_kit_writes(test, &book, part, (moveover_pen){MOVEOVER_OLD_WAY, 5});
        CHECK_EQ_U64(test, quiet(&book, part, 107), 0);
    }
    CHECK_EQ_U64(test, moveover_look(&book, MOVEOVER_LANDING, 107).compared, 140);
    CHECK_EQ_U64(test, moveover_kit_back(&book, MOVEOVER_RUNS), MOVEOVER_APPLIED);
    moveover_kit_writes(test, &book, MOVEOVER_RUNS, (moveover_pen){MOVEOVER_OLD_WAY, 6});
    for (moveover_part part = MOVEOVER_TICKETS; part <= MOVEOVER_CODE; part++) {
        moveover_kit_writes(test, &book, part, (moveover_pen){MOVEOVER_OLD_WAY, 5});
    }
}

static void t_the_old_way_has_nothing_to_go_back_from(ctest_t *test) {
    moveover book = {0};
    moveover_fact tickets = {.kind = MOVEOVER_WENT_BACK, .part = MOVEOVER_TICKETS};
    moveover_fact code = {.kind = MOVEOVER_WENT_BACK, .part = MOVEOVER_CODE};
    back_from_tickets(test, &book);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_TICKETS, 107), MOVEOVER_TOO_FEW_DAYS);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_TICKETS, 108, 109, 3});
    moveover_kit_refused(test, &book, tickets, MOVEOVER_HAS_NOT_MOVED);
    moveover_kit_refused(test, &book, code, MOVEOVER_HAS_NOT_MOVED);
}

static void t_going_back_begins_the_days_of_waiting_parts_again(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 107, 3});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_TICKETS, 101, 105, 3});
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 107), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, quiet(&book, MOVEOVER_TICKETS, 105), 5);
    CHECK_EQ_U64(test, moveover_kit_back(&book, MOVEOVER_RUNS), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, quiet(&book, MOVEOVER_TICKETS, 105), 0);
    moveover_kit_writes(test, &book, MOVEOVER_TICKETS, (moveover_pen){MOVEOVER_OLD_WAY, 0});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_TICKETS, 106, 106, 3});
    CHECK_EQ_U64(test, quiet(&book, MOVEOVER_TICKETS, 106), 1);
}

static void t_an_old_writer_number_may_not_write(ctest_t *test) {
    moveover book = {0};
    only(test, &book, (moveover_pen){MOVEOVER_OLD_WAY, 0});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 107, 3});
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 107), MOVEOVER_APPLIED);
    only(test, &book, (moveover_pen){MOVEOVER_NEW_WAY, 1});
    CHECK_EQ_U64(test, moveover_kit_back(&book, MOVEOVER_RUNS), MOVEOVER_APPLIED);
    only(test, &book, (moveover_pen){MOVEOVER_OLD_WAY, 2});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 108, 114, 3});
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 114), MOVEOVER_APPLIED);
    only(test, &book, (moveover_pen){MOVEOVER_NEW_WAY, 3});
    CHECK_EQ_U64(test, moveover_kit_back(&book, MOVEOVER_RUNS), MOVEOVER_APPLIED);
    only(test, &book, (moveover_pen){MOVEOVER_OLD_WAY, 4});
}

static void t_a_later_move_leaves_the_writers_before_it(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 107, 3});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_TICKETS, 101, 107, 3});
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 107), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_TICKETS, 107), MOVEOVER_APPLIED);
    CHECK(test, moveover_may_write(&book, MOVEOVER_RUNS, &(moveover_pen){MOVEOVER_NEW_WAY, 1}));
    CHECK(test, moveover_may_write(&book, MOVEOVER_TICKETS, &(moveover_pen){MOVEOVER_NEW_WAY, 2}));
    CHECK(test, !moveover_may_write(&book, MOVEOVER_TICKETS, &(moveover_pen){MOVEOVER_NEW_WAY, 1}));
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_RUNS, 107), MOVEOVER_HAS_MOVED);
}

CTEST_SUITE("moveover_writer",
            {"the_code_does_not_move_before_the_landing_order", t_the_code_does_not_move_before_the_landing_order},
            {"going_back_needs_nothing", t_going_back_needs_nothing},
            {"the_old_way_has_nothing_to_go_back_from", t_the_old_way_has_nothing_to_go_back_from},
            {"going_back_begins_the_days_of_waiting_parts_again", t_going_back_begins_the_days_of_waiting_parts_again},
            {"an_old_writer_number_may_not_write", t_an_old_writer_number_may_not_write},
            {"a_later_move_leaves_the_writers_before_it", t_a_later_move_leaves_the_writers_before_it})
