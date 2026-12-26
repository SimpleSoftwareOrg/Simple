#include "lib/ds/moveover/tests/moveover_kit.h"

#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moveover/moveover.h"

moveover_fact moveover_kit_told(moveover_part part, uint32_t day, moveover_kit_figures figures) {
    moveover_fact fact = {.kind = MOVEOVER_DAY, .part = part, .day = day};
    fact.compared = figures.compared;
    fact.differed = figures.differed;
    fact.explained = figures.explained;
    return fact;
}

moveover_rc moveover_kit_day(moveover *book, moveover_part part, uint32_t day, moveover_kit_figures figures) {
    moveover_fact fact = moveover_kit_told(part, day, figures);
    return moveover_apply(book, &fact);
}

void moveover_kit_days(ctest_t *test, moveover *book, moveover_kit_span span) {
    for (uint32_t day = span.first; day <= span.last; day++) {
        moveover_rc answer = moveover_kit_day(book, span.part, day, (moveover_kit_figures){.compared = span.compared});
        CHECK_EQ_U64(test, answer, MOVEOVER_APPLIED);
    }
}

moveover_fact moveover_kit_wish(moveover_part part, uint32_t today) {
    return (moveover_fact){.kind = MOVEOVER_MOVED, .part = part, .day = today};
}

moveover_rc moveover_kit_move(moveover *book, moveover_part part, uint32_t today) {
    moveover_fact fact = moveover_kit_wish(part, today);
    return moveover_apply(book, &fact);
}

moveover_rc moveover_kit_back(moveover *book, moveover_part part) {
    return moveover_apply(book, &(moveover_fact){.kind = MOVEOVER_WENT_BACK, .part = part});
}

void moveover_kit_all(ctest_t *test, moveover *book) {
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_CODE; part++) {
        moveover_kit_days(test, book, (moveover_kit_span){part, 101, 107, 20});
    }
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_CODE; part++) {
        CHECK_EQ_U64(test, moveover_kit_move(book, part, 107), MOVEOVER_APPLIED);
    }
}

void moveover_kit_refused(ctest_t *test, moveover *book, moveover_fact fact, moveover_rc wanted) {
    moveover before = *book;
    CHECK_EQ_U64(test, moveover_apply(book, &fact), wanted);
    CHECK_EQ_MEM(test, book, sizeof *book, &before, sizeof before);
}

void moveover_kit_writes(ctest_t *test, const moveover *book, moveover_part part, moveover_pen wanted) {
    moveover_pen pen = moveover_writer(book, part);
    CHECK_EQ_U64(test, pen.who, wanted.who);
    CHECK_EQ_U64(test, pen.number, wanted.number);
}
