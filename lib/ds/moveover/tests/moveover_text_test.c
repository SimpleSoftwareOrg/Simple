#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/ds/moveover/moveover.h"
#include "lib/ds/moveover/tests/moveover_kit.h"

static char g_text[MOVEOVER_TEXT_BYTES];

static const char *line(const moveover *book, moveover_part part, uint32_t today) {
    core_buf_t into;
    moveover_view view = moveover_look(book, part, today);
    if (!core_buf_init(&into, g_text, sizeof g_text)) return "no room";
    moveover_put(&into, &view);
    return core_buf_overflow(&into) ? "too long" : core_buf_cstr(&into);
}

static void move_two(ctest_t *test, moveover *book) {
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_TICKETS; part++) {
        moveover_kit_days(test, book, (moveover_kit_span){part, 101, 107, 3});
    }
    CHECK_EQ_STR(test, line(book, MOVEOVER_RUNS, 107), "runs and reviews: may move");
    CHECK_EQ_STR(test, line(book, MOVEOVER_TICKETS, 107), "tickets: waits for runs and reviews");
    CHECK_EQ_U64(test, moveover_kit_move(book, MOVEOVER_RUNS, 107), MOVEOVER_APPLIED);
    CHECK_EQ_U64(test, moveover_kit_move(book, MOVEOVER_TICKETS, 107), MOVEOVER_APPLIED);
    CHECK_EQ_STR(test, line(book, MOVEOVER_TICKETS, 107), "tickets: moved");
}

static void t_the_line_names_what_is_missing(ctest_t *test) {
    moveover book = {0};
    move_two(test, &book);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 101, 104, 13});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 105, 105, 12});
    CHECK_EQ_STR(test, line(&book, MOVEOVER_LANDING, 105), "landing order: day 5 of 7, 64 of 100");
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 106, 107, 1});
    CHECK_EQ_STR(test, line(&book, MOVEOVER_LANDING, 107), "landing order: 66 of 100");
    CHECK_EQ_STR(test, line(&book, MOVEOVER_LANDING, 109), "landing order: day 0 of 7, 66 of 100");
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 108, 108, 34});
    CHECK_EQ_STR(test, line(&book, MOVEOVER_LANDING, 108), "landing order: may move");
    CHECK_EQ_STR(test, line(&book, MOVEOVER_LANDING, 110), "landing order: day 0 of 7");
}

static void t_the_beginning_has_a_line_for_each_part(ctest_t *test) {
    moveover book = {0};
    CHECK_EQ_STR(test, line(&book, MOVEOVER_NO_PART, 0), "no such part");
    CHECK_EQ_STR(test, line(&book, MOVEOVER_RUNS, 0), "runs and reviews: day 0 of 7");
    CHECK_EQ_STR(test, line(&book, MOVEOVER_LANDING, 0), "landing order: day 0 of 7, 0 of 100, waits for runs and reviews");
    CHECK_EQ_STR(test, line(&book, MOVEOVER_CODE, 0), "home of the code: day 0 of 7, waits for runs and reviews");
}

CTEST_SUITE("moveover_text",
            {"the_line_names_what_is_missing", t_the_line_names_what_is_missing},
            {"the_beginning_has_a_line_for_each_part", t_the_beginning_has_a_line_for_each_part})
