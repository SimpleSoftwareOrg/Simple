#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/shared/watchbook/tests/watchbook_kit.h"

static const core_str_t NOBODY = {NULL, 0};

static void t_the_module_only_folds(ctest_t *test) {
    CHECK_EQ_STR(test, watchbook_module.name, "notify.watchbook");
    CHECK_EQ_U64(test, watchbook_module.handler_count, 0);
    CHECK_EQ_STR(test, watchbook_module.selectors[0].name, "notify.watch");
    CHECK_EQ_U64(test, watchbook_module.selectors[0].fold_count, 2);
    CHECK_EQ_U64(test, watchbook_module.state_bytes, sizeof(watchbook_state));
}

static void t_an_alarm_begins_once_and_goes_to_the_past(ctest_t *test) {
    watchbook_state book = {0};
    const watchbook_row *row;
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 100, .rule = NOTIFY_WATCH_SLOW, .subject = ""});
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 200, .rule = NOTIFY_WATCH_SLOW, .subject = ""});
    CHECK_EQ_U64(test, book.open_count, 1);
    CHECK_EQ_U64(test, book.unapplied, 1);
    row = watchbook_find(&book, NOTIFY_WATCH_SLOW, NOBODY);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_I64(test, row->began_us, 100);
    CHECK_EQ_I64(test, row->value, 7);
    CHECK_EQ_I64(test, row->limit, 3);
    CHECK_EQ_U64(test, row->program[5], 6);
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_OVER, .time_us = 300, .rule = NOTIFY_WATCH_SLOW, .subject = ""});
    CHECK(test, watchbook_find(&book, NOTIFY_WATCH_SLOW, NOBODY) == NULL);
    CHECK_EQ_U64(test, book.open_count, 0);
    row = watchbook_past_at(&book, 0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_I64(test, row->began_us, 100);
    CHECK_EQ_I64(test, row->over_us, 300);
    CHECK_EQ_I64(test, row->over_value, 7);
}

static void t_an_end_without_a_beginning_changes_nothing(ctest_t *test) {
    watchbook_state book = {0};
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_OVER, .time_us = 300, .rule = NOTIFY_WATCH_TURN, .subject = ""});
    CHECK_EQ_U64(test, book.past_count, 0);
    CHECK_EQ_U64(test, book.unapplied, 1);
}

static void t_two_tables_are_two_alarms_and_keep_their_order(ctest_t *test) {
    watchbook_state book = {0};
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1, .rule = NOTIFY_WATCH_ROOM, .subject = "a.book rows"});
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 2, .rule = NOTIFY_WATCH_ROOM, .subject = "b.book rows"});
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 3, .rule = NOTIFY_WATCH_ROOM, .subject = "c.book rows"});
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_OVER, .time_us = 4, .rule = NOTIFY_WATCH_ROOM, .subject = "a.book rows"});
    CHECK_EQ_U64(test, book.open_count, 2);
    CHECK(test, core_str_eq(watchbook_subject(watchbook_open_at(&book, 0)), core_str_from_cstr("b.book rows")));
    CHECK(test, core_str_eq(watchbook_subject(watchbook_open_at(&book, 1)), core_str_from_cstr("c.book rows")));
    CHECK(test, watchbook_open_at(&book, 2) == NULL);
    CHECK_EQ_U64(test, book.open[2].rule, 0);
}

static void t_a_full_book_refuses_and_the_past_keeps_the_newest(ctest_t *test) {
    watchbook_state book = {0};
    char name[16];
    for (int index = 0; index < WATCHBOOK_OPEN + 1; index++) {
        snprintf(name, sizeof name, "table %d", index);
        watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = index, .rule = NOTIFY_WATCH_ROOM, .subject = name});
    }
    CHECK(test, watchbook_full(&book));
    CHECK_EQ_U64(test, book.unapplied, 1);
    for (int index = 0; index < WATCHBOOK_PAST + 3; index++) {
        watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_OVER, .time_us = index, .rule = NOTIFY_WATCH_ROOM, .subject = "table 0"});
        watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = index, .rule = NOTIFY_WATCH_ROOM, .subject = "table 0"});
    }
    CHECK_EQ_U64(test, book.past_count, WATCHBOOK_PAST);
    CHECK_EQ_I64(test, watchbook_past_at(&book, 0)->over_us, WATCHBOOK_PAST + 2);
    CHECK_EQ_I64(test, watchbook_past_at(&book, WATCHBOOK_PAST - 1)->over_us, 3);
    CHECK(test, watchbook_past_at(&book, WATCHBOOK_PAST) == NULL);
}

static void t_a_broken_event_is_counted_and_left(ctest_t *test) {
    watchbook_state book = {0};
    const notify_watch good = {.value = 1, .limit = 1, .rule = NOTIFY_WATCH_GROWTH};
    notify_watch bad = good;
    bad.rule = NOTIFY_WATCH_RULE_LAST + 1;
    watchbook_kit_fold(&book, &(ev_head){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1}, &bad, NOBODY);
    bad = good;
    bad.value = -1;
    watchbook_kit_fold(&book, &(ev_head){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1}, &bad, NOBODY);
    bad = good;
    bad.reserved[6] = 1;
    watchbook_kit_fold(&book, &(ev_head){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1}, &bad, NOBODY);
    watchbook_kit_fold(&book, &(ev_head){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1}, &good, core_str_from_cstr("tail"));
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1, .rule = NOTIFY_WATCH_GROWTH, .subject = "a subject it may not have"});
    watchbook_kit_tell(&book, &(watchbook_told){.kind = NOTIFY_WATCH_BEGAN, .time_us = 1, .rule = NOTIFY_WATCH_ROOM, .subject = ""});
    CHECK_EQ_U64(test, book.open_count, 0);
    CHECK_EQ_U64(test, book.unapplied, 6);
}

static void t_no_book_is_a_full_book_without_rows(ctest_t *test) {
    CHECK(test, watchbook_full(NULL));
    CHECK(test, watchbook_open_at(NULL, 0) == NULL);
    CHECK(test, watchbook_past_at(NULL, 0) == NULL);
    CHECK(test, watchbook_find(NULL, NOTIFY_WATCH_SLOW, NOBODY) == NULL);
    CHECK_EQ_U64(test, watchbook_subject(NULL).len, 0);
}

CTEST_SUITE("watchbook", {"the_module_only_folds", t_the_module_only_folds},
            {"an_alarm_begins_once_and_goes_to_the_past", t_an_alarm_begins_once_and_goes_to_the_past},
            {"an_end_without_a_beginning_changes_nothing", t_an_end_without_a_beginning_changes_nothing},
            {"two_tables_are_two_alarms_and_keep_their_order", t_two_tables_are_two_alarms_and_keep_their_order},
            {"a_full_book_refuses_and_the_past_keeps_the_newest", t_a_full_book_refuses_and_the_past_keeps_the_newest},
            {"a_broken_event_is_counted_and_left", t_a_broken_event_is_counted_and_left},
            {"no_book_is_a_full_book_without_rows", t_no_book_is_a_full_book_without_rows})
