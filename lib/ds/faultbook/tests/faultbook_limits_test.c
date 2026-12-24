#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { MOST = FAULTBOOK_OPEN_MOST, ROWS = FAULTBOOK_ROWS, KINDS = FAULTBOOK_KINDS, NEXT = 100000, TODAY = FAULTBOOK_KIT_TODAY };
enum { KIND = FAULTBOOK_KIT_KIND, YES = FAULTBOOK_KIT_ANSWER_YES, END = FAULTBOOK_KIT_END };

static faultbook g_book;

static void open_up_to(uint64_t first, uint64_t last) {
    for (uint64_t fault = first; fault <= last; fault++) {
        faultbook_fact fact = faultbook_kit_opening(fault, 0);
        faultbook_apply(&g_book, &fact);
    }
}

static void enter(uint64_t fault, uint64_t kind, faultbook_what what) {
    faultbook_fact fact = {.what = what, .fault = fault, .kind = kind, .answer = FAULTBOOK_LIMIT};
    faultbook_apply(&g_book, &fact);
}

static void guard(uint64_t fault, uint64_t kind) {
    open_up_to(fault, fault);
    enter(fault, kind, FAULTBOOK_KIND_NAMED);
    enter(fault, kind, FAULTBOOK_ANSWER_CHOSEN);
    enter(fault, kind, FAULTBOOK_PROVEN);
    enter(fault, kind, FAULTBOOK_ASKED_TO_CLOSE);
}

static void t_a_full_book_refuses_a_new_fault_and_says_so(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    open_up_to(1, MOST - 1);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, MOST, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, 0), FAULTBOOK_FULL);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, 1, YES, END), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, 1, TODAY), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, 0), FAULTBOOK_FULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, 1, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_choose(&g_book, 1, FAULTBOOK_LIMIT, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_prove(&g_book, 1, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, g_book.held, MOST);
}

static void t_the_fault_closed_first_leaves_first(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    open_up_to(1, 2);
    for (uint64_t fault = ROWS; fault > 2; fault--) guard(fault, KIND);
    guard(2, KIND);
    CHECK_EQ_U64(test, g_book.count, ROWS);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, ROWS), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, ROWS)->control, FAULTBOOK_CONTROL_NOT_ENOUGH);
    CHECK(test, faultbook_find(&g_book, ROWS - 1) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT + 1, 0), FAULTBOOK_YES);
    CHECK(test, faultbook_find(&g_book, ROWS) == NULL);
    CHECK(test, faultbook_find(&g_book, ROWS - 2) != NULL);
    CHECK(test, faultbook_find(&g_book, 1) != NULL);
    CHECK(test, faultbook_find(&g_book, 2) != NULL);
    CHECK_EQ_U64(test, g_book.count, ROWS);
}

static void t_a_kind_too_many_is_refused(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    for (uint64_t kind = 1; kind < KINDS; kind++) guard(kind, kind);
    faultbook_kit_open(&g_book, NEXT, 0);
    faultbook_kit_open(&g_book, NEXT + 1, 0);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT, KINDS), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 1, KINDS + 1), FAULTBOOK_KINDS_FULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 1, 1), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, g_book.kind_count, KINDS);
}

static void t_an_opening_says_where_the_fault_was_seen(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(1, 0);
    memset(&g_book, 0, sizeof g_book);
    fact.seen = FAULTBOOK_SEEN_NOWHERE;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_INCOMPLETE);
    fact.seen = (faultbook_seen)(FAULTBOOK_SEEN_ON_RED_MAIN + 1);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, 0, 1), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, 1, 1), FAULTBOOK_INCOMPLETE);
    fact.seen = FAULTBOOK_SEEN_ON_RED_MAIN;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, 1)->seen, FAULTBOOK_SEEN_ON_RED_MAIN);
    CHECK_EQ_U64(test, faultbook_find(&g_book, 1)->tree[0], 1);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_FAULT_KNOWN);
}

static void t_an_unknown_fact_is_refused(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(1, 0);
    memset(&g_book, 0, sizeof g_book);
    fact.what = FAULTBOOK_NO_FACT;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_UNKNOWN_FACT);
    fact.what = (faultbook_what)(FAULTBOOK_SWEEP_FINISHED + 1);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_UNKNOWN_FACT);
}

CTEST_SUITE("faultbook_limits",
            {"a_full_book_refuses_a_new_fault_and_says_so", t_a_full_book_refuses_a_new_fault_and_says_so},
            {"the_fault_closed_first_leaves_first", t_the_fault_closed_first_leaves_first},
            {"a_kind_too_many_is_refused", t_a_kind_too_many_is_refused},
            {"an_opening_says_where_the_fault_was_seen", t_an_opening_says_where_the_fault_was_seen},
            {"an_unknown_fact_is_refused", t_an_unknown_fact_is_refused})
