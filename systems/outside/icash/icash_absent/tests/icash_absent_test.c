#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_absent/icash_absent.h"

enum { FIRST_ID = 7001, HOUR_S = 3600, START_S = 1800000000 };

static icash_absent table;

static void emptied(void) {
    memset(&table, 0, sizeof table);
}

static void t_a_full_table_takes_an_uncounted_row_then_goes_round(ctest_t *test) {
    emptied();
    icash_absent_track(&table, 0);
    CHECK(test, icash_absent_of(&table, 0) == NULL);
    for (uint32_t index = 0; index < ICASH_ABSENT_CAP; index++) icash_absent_track(&table, FIRST_ID + index);
    icash_absent_track(&table, FIRST_ID);
    CHECK_EQ_U64(test, table.rows[1].receipt, FIRST_ID + 1);
    for (uint32_t index = 0; index < ICASH_ABSENT_CAP; index++) icash_absent_note(&table, FIRST_ID + index, START_S);
    icash_absent_drop(&table, FIRST_ID + 3);
    icash_absent_track(&table, FIRST_ID + 100);
    CHECK_EQ_U64(test, table.rows[3].receipt, FIRST_ID + 100);
    icash_absent_note(&table, FIRST_ID + 100, START_S);
    icash_absent_track(&table, FIRST_ID + 200);
    CHECK_EQ_U64(test, table.rows[0].receipt, FIRST_ID + 200);
    CHECK_EQ_U64(test, table.next, 1);
    CHECK(test, icash_absent_of(&table, FIRST_ID) == NULL);
}

static void t_a_note_counts_and_moves_the_times(ctest_t *test) {
    emptied();
    icash_absent_note(&table, FIRST_ID, START_S);
    CHECK(test, icash_absent_of(&table, FIRST_ID) == NULL);
    icash_absent_track(&table, FIRST_ID);
    icash_absent_note(&table, FIRST_ID, 0);
    CHECK_EQ_U64(test, icash_absent_count(&table, FIRST_ID), 1);
    CHECK_EQ_I64(test, icash_absent_of(&table, FIRST_ID)->first_utc, 0);
    icash_absent_note(&table, FIRST_ID, START_S);
    icash_absent_note(&table, FIRST_ID, START_S + HOUR_S);
    icash_absent_note(&table, FIRST_ID, START_S - HOUR_S);
    CHECK_EQ_U64(test, icash_absent_count(&table, FIRST_ID), 4);
    CHECK_EQ_I64(test, icash_absent_of(&table, FIRST_ID)->first_utc, START_S - HOUR_S);
    CHECK_EQ_I64(test, icash_absent_of(&table, FIRST_ID)->last_utc, START_S - HOUR_S);
}

static void t_drop_empties_the_row_and_clear_keeps_the_receipt(ctest_t *test) {
    emptied();
    icash_absent_track(&table, FIRST_ID);
    icash_absent_note(&table, FIRST_ID, START_S);
    icash_absent_clear(&table, FIRST_ID);
    CHECK_EQ_U64(test, icash_absent_count(&table, FIRST_ID), 0);
    CHECK(test, icash_absent_of(&table, FIRST_ID) != NULL);
    icash_absent_drop(&table, FIRST_ID);
    CHECK(test, icash_absent_of(&table, FIRST_ID) == NULL);
    CHECK_EQ_U64(test, icash_absent_count(&table, FIRST_ID), 0);
    CHECK(test, icash_absent_of(NULL, FIRST_ID) == NULL);
}

static void t_the_third_answer_two_hours_on_is_due(ctest_t *test) {
    emptied();
    icash_absent_track(&table, FIRST_ID);
    CHECK(test, !icash_absent_due(&table, FIRST_ID, START_S + 2 * HOUR_S));
    icash_absent_note(&table, FIRST_ID, START_S);
    icash_absent_note(&table, FIRST_ID, START_S + HOUR_S);
    CHECK(test, !icash_absent_due(&table, FIRST_ID, START_S + HOUR_S));
    CHECK(test, icash_absent_due(&table, FIRST_ID, START_S + ICASH_ABSENT_SPAN_S));
    CHECK(test, !icash_absent_due(&table, FIRST_ID, START_S + HOUR_S - 1));
    CHECK(test, !icash_absent_due(&table, FIRST_ID + 1, START_S + ICASH_ABSENT_SPAN_S));
}

static void t_only_due_answers_count_as_puts_and_giving_up_is_said(ctest_t *test) {
    int64_t hour = 0;
    emptied();
    icash_absent_track(&table, FIRST_ID);
    for (; hour < 2 + ICASH_ABSENT_PUTS; hour++) {
        CHECK(test, !icash_absent_spent(&table, FIRST_ID));
        icash_absent_note(&table, FIRST_ID, START_S + hour * HOUR_S);
    }
    CHECK(test, icash_absent_spent(&table, FIRST_ID));
    for (; hour < 20; hour++) icash_absent_note(&table, FIRST_ID, START_S + hour * HOUR_S);
    CHECK_EQ_U64(test, icash_absent_of(&table, FIRST_ID)->puts, ICASH_ABSENT_PUTS);
    CHECK(test, !icash_absent_given_up(&table, FIRST_ID));
    icash_absent_give_up(&table, FIRST_ID);
    CHECK(test, icash_absent_given_up(&table, FIRST_ID) && icash_absent_spent(&table, FIRST_ID));
    CHECK(test, !icash_absent_given_up(&table, FIRST_ID + 1) && !icash_absent_spent(&table, FIRST_ID + 1));
}

static void t_a_failure_keeps_the_puts_and_a_drop_forgets_them(ctest_t *test) {
    emptied();
    icash_absent_track(&table, FIRST_ID);
    for (int64_t hour = 0; hour < 4; hour++) icash_absent_note(&table, FIRST_ID, START_S + hour * HOUR_S);
    CHECK_EQ_U64(test, icash_absent_of(&table, FIRST_ID)->puts, 2);
    icash_absent_clear(&table, FIRST_ID);
    CHECK_EQ_U64(test, icash_absent_of(&table, FIRST_ID)->puts, 2);
    CHECK_EQ_U64(test, icash_absent_count(&table, FIRST_ID), 0);
    icash_absent_drop(&table, FIRST_ID);
    icash_absent_track(&table, FIRST_ID);
    CHECK_EQ_U64(test, icash_absent_of(&table, FIRST_ID)->puts, 0);
}

CTEST_SUITE("icash_absent",
            {"a_full_table_takes_an_uncounted_row_then_goes_round",
             t_a_full_table_takes_an_uncounted_row_then_goes_round},
            {"a_note_counts_and_moves_the_times", t_a_note_counts_and_moves_the_times},
            {"drop_empties_the_row_and_clear_keeps_the_receipt", t_drop_empties_the_row_and_clear_keeps_the_receipt},
            {"the_third_answer_two_hours_on_is_due", t_the_third_answer_two_hours_on_is_due},
            {"only_due_answers_count_as_puts_and_giving_up_is_said", t_only_due_answers_count_as_puts_and_giving_up_is_said},
            {"a_failure_keeps_the_puts_and_a_drop_forgets_them", t_a_failure_keeps_the_puts_and_a_drop_forgets_them})
