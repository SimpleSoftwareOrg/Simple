#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/tests/faultbook_kit.h"

enum { MOST = FAULTBOOK_OPEN_MOST, ROWS = FAULTBOOK_ROWS, KINDS = FAULTBOOK_KINDS, SWEEPS = FAULTBOOK_SWEEPS, NEXT = 100000 };
enum { KIND = FAULTBOOK_KIT_KIND, OTHER_KIND = FAULTBOOK_KIT_OTHER_KIND, YES = FAULTBOOK_KIT_ANSWER_YES };

static const uint64_t NOW = FAULTBOOK_KIT_NOW;
static const uint64_t END = FAULTBOOK_KIT_END;
static faultbook g_book;

static void open_up_to(uint64_t first, uint64_t last) {
    for (uint64_t fault = first; fault <= last; fault++) {
        faultbook_fact fact = faultbook_kit_opening(fault, 0);
        (void)faultbook_apply(&g_book, &fact);
    }
}

static void enter(uint64_t fault, uint64_t kind, faultbook_what what) {
    faultbook_fact fact = {.what = what, .fault = fault, .kind = kind, .answer = FAULTBOOK_LIMIT, .answered = 1, .yes = YES};
    fact.item = faultbook_kit_item(fault);
    (void)faultbook_apply(&g_book, &fact);
}

static void guard(uint64_t fault, uint64_t kind) {
    open_up_to(fault, fault);
    enter(fault, kind, FAULTBOOK_KIND_NAMED);
    enter(fault, kind, FAULTBOOK_ANSWER_CHOSEN);
    enter(fault, kind, FAULTBOOK_PROVEN);
    enter(fault, kind, FAULTBOOK_ITEM_GOES_TO_LANDING);
    enter(fault, kind, FAULTBOOK_ITEM_WAITS);
    enter(fault, kind, FAULTBOOK_ASKED_TO_CLOSE);
}

static void t_a_full_book_refuses_a_new_fault_and_says_so(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    open_up_to(1, MOST - 1);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, MOST, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, 0), FAULTBOOK_FULL);
    (void)faultbook_kit_land(&g_book, 1);
    CHECK_EQ_U64(test, faultbook_kit_excuse(&g_book, 1, YES, END), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_close(&g_book, 1, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, 0), FAULTBOOK_FULL);
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, 1, YES), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, NEXT, 0), FAULTBOOK_YES);
    CHECK_EQ_U64(test, g_book.held, MOST);
}

static void t_a_fault_opens_again_in_a_full_book(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    guard(1, KIND);
    guard(2, KIND);
    open_up_to(NEXT, NEXT + MOST - 1);
    CHECK_EQ_U64(test, g_book.held, MOST);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, 1), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_back(&g_book, 2), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_again(&g_book, 1, NOW), FAULTBOOK_YES);
    CHECK_EQ_U64(test, g_book.held, MOST + 2);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, ROWS, 0), FAULTBOOK_FULL);
    for (uint64_t fault = 0; fault < 3; fault++) {
        CHECK_EQ_U64(test, faultbook_kit_open(&g_book, ROWS, 0), FAULTBOOK_FULL);
        (void)faultbook_kit_none(&g_book, NEXT + fault, YES);
    }
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, ROWS, 0), FAULTBOOK_YES);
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

static void t_a_kind_remembers_its_first_fault_when_it_has_left(ctest_t *test) {
    faultbook_ask ask = {0};
    memset(&g_book, 0, sizeof g_book);
    open_up_to(1, 1);
    enter(1, OTHER_KIND, FAULTBOOK_KIND_NAMED);
    for (uint64_t fault = 2; fault != 0; fault--) guard(fault, OTHER_KIND);
    guard(3, OTHER_KIND);
    for (uint64_t fault = 4; fault <= ROWS; fault++) guard(fault, KIND);
    open_up_to(NEXT, NEXT + 2);
    for (uint64_t fault = 1; fault < 4; fault++) CHECK(test, faultbook_find(&g_book, fault) == NULL);
    CHECK_EQ_U64(test, faultbook_find_kind(&g_book, OTHER_KIND)->faults, 3);
    (void)faultbook_kit_kind(&g_book, NEXT, OTHER_KIND);
    CHECK(test, faultbook_next_to_sweep(&g_book, NOW, &ask));
    CHECK_EQ_U64(test, ask.kind, OTHER_KIND);
    CHECK_EQ_U64(test, ask.pair[0].fault, 1);
    CHECK_EQ_U64(test, ask.pair[0].item.seq, 1);
    CHECK_EQ_U64(test, ask.pair[0].writer, FAULTBOOK_KIT_WRITERS + 1);
    CHECK_EQ_U64(test, ask.pair[1].fault, NEXT);
}

static void begin_with_another_kind(void) {
    memset(&g_book, 0, sizeof g_book);
    open_up_to(1, 2);
    enter(1, OTHER_KIND, FAULTBOOK_KIND_NAMED);
}

static void the_next_one_is_the_first_of_its_kind(ctest_t *test) {
    for (uint64_t fault = 3; fault <= ROWS; fault++) guard(fault, KIND);
    open_up_to(NEXT, NEXT);
    CHECK(test, faultbook_find(&g_book, 1) == NULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT, OTHER_KIND), FAULTBOOK_YES);
}

static void t_a_double_that_has_left_is_no_first_of_its_kind(ctest_t *test) {
    begin_with_another_kind();
    CHECK_EQ_U64(test, faultbook_kit_double(&g_book, 1, 2), FAULTBOOK_YES);
    the_next_one_is_the_first_of_its_kind(test);
}

static void t_a_fault_that_was_none_and_has_left_is_no_first_of_its_kind(ctest_t *test) {
    begin_with_another_kind();
    CHECK_EQ_U64(test, faultbook_kit_none(&g_book, 1, YES), FAULTBOOK_YES);
    the_next_one_is_the_first_of_its_kind(test);
}

static void t_a_kind_too_many_is_refused(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    for (uint64_t kind = 1; kind < KINDS; kind++) guard(kind, kind);
    (void)faultbook_kit_open(&g_book, NEXT, 0);
    (void)faultbook_kit_open(&g_book, NEXT + 1, 0);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT, KINDS), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 1, KINDS + 1), FAULTBOOK_KINDS_FULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 1, 1), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, g_book.kind_count, KINDS);
}

static void open_in(uint64_t fault, uint32_t project, uint64_t kind) {
    faultbook_fact fact = faultbook_kit_opening(fault, 0);
    fact.project = project;
    (void)faultbook_apply(&g_book, &fact);
    if (kind != 0) enter(fault, kind, FAULTBOOK_KIND_NAMED);
}

static void t_a_sweep_too_many_is_refused(ctest_t *test) {
    memset(&g_book, 0, sizeof g_book);
    open_in(1, 1, KIND);
    for (uint32_t project = 2; project < SWEEPS; project++) {
        open_in(project, project, KIND);
        enter(project, KIND, FAULTBOOK_WAS_NONE);
    }
    CHECK_EQ_U64(test, g_book.sweep_count, SWEEPS - 1);
    open_in(NEXT, 1, OTHER_KIND);
    open_in(NEXT + 1, 2, 0);
    open_in(NEXT + 2, 1, 0);
    open_in(NEXT + 3, SWEEPS, 0);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 1, OTHER_KIND), FAULTBOOK_SWEEPS_FULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 2, OTHER_KIND), FAULTBOOK_ASKS_FOR_A_SWEEP);
    CHECK_EQ_U64(test, g_book.sweep_count, SWEEPS);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 3, KIND), FAULTBOOK_SWEEPS_FULL);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 1, KIND), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_kit_kind(&g_book, NEXT + 3, KIND + 2), FAULTBOOK_YES);
}

static void t_an_opening_without_its_numbers_is_refused(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(1, 0);
    memset(&g_book, 0, sizeof g_book);
    fact.item.seq = 0;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_INCOMPLETE);
    fact.item.seq = 1;
    fact.project = 0;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_INCOMPLETE);
    fact.project = 1;
    fact.seen = (faultbook_seen)(FAULTBOOK_SEEN_BY_TEST_RUN + 1);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_INCOMPLETE);
    CHECK_EQ_U64(test, faultbook_kit_open(&g_book, 1, 1), FAULTBOOK_INCOMPLETE);
    fact.seen = FAULTBOOK_SEEN_NOT_SAID;
    fact.fault = 0;
    fact.earlier = 1;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_INCOMPLETE);
}

static void t_an_opening_need_not_say_where_the_fault_was_seen(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(1, 0);
    memset(&g_book, 0, sizeof g_book);
    fact.seen = FAULTBOOK_SEEN_NOT_SAID;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, 1)->seen, FAULTBOOK_SEEN_NOT_SAID);
    CHECK_EQ_U64(test, faultbook_find(&g_book, 1)->tree[0], 1);
    fact.item.seq = 2;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_FAULT_KNOWN);
    fact.fault = 2;
    fact.seen = FAULTBOOK_SEEN_BY_TEST_RUN;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_YES);
    CHECK_EQ_U64(test, faultbook_find(&g_book, 2)->seen, FAULTBOOK_SEEN_BY_TEST_RUN);
}

static void t_an_unknown_fact_is_refused(ctest_t *test) {
    faultbook_fact fact = faultbook_kit_opening(1, 0);
    memset(&g_book, 0, sizeof g_book);
    fact.what = FAULTBOOK_NO_FACT;
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_UNKNOWN_FACT);
    fact.what = (faultbook_what)(FAULTBOOK_SWEEP_NOT_TAKEN + 1);
    CHECK_EQ_U64(test, faultbook_kit_try(&g_book, &fact), FAULTBOOK_UNKNOWN_FACT);
}

CTEST_SUITE("faultbook_limits",
            {"a_full_book_refuses_a_new_fault_and_says_so", t_a_full_book_refuses_a_new_fault_and_says_so},
            {"a_fault_opens_again_in_a_full_book", t_a_fault_opens_again_in_a_full_book},
            {"the_fault_closed_first_leaves_first", t_the_fault_closed_first_leaves_first},
            {"a_kind_remembers_its_first_fault_when_it_has_left", t_a_kind_remembers_its_first_fault_when_it_has_left},
            {"a_double_that_has_left_is_no_first_of_its_kind", t_a_double_that_has_left_is_no_first_of_its_kind},
            {"a_fault_that_was_none_and_has_left_is_no_first_of_its_kind", t_a_fault_that_was_none_and_has_left_is_no_first_of_its_kind},
            {"a_kind_too_many_is_refused", t_a_kind_too_many_is_refused},
            {"a_sweep_too_many_is_refused", t_a_sweep_too_many_is_refused},
            {"an_opening_without_its_numbers_is_refused", t_an_opening_without_its_numbers_is_refused},
            {"an_opening_need_not_say_where_the_fault_was_seen", t_an_opening_need_not_say_where_the_fault_was_seen},
            {"an_unknown_fact_is_refused", t_an_unknown_fact_is_refused})
