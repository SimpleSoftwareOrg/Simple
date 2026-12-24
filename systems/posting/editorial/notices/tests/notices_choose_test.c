#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notices/tests/notices_bench.h"

static notices_bench choose_bench;

static notices_class class_at(const posting_alert_record *record, int64_t utc) {
    const notices_facts facts = notices_bench_facts(utc);
    return notices_class_of(&facts, record);
}

static void t_notices_every_kind_has_its_class(ctest_t *test) {
    static const uint8_t at_once[] = {POSTING_ALERT_CHANNEL_HALTED, POSTING_ALERT_REFRESH_FAILED, POSTING_ALERT_DESK_STOPPED,
                                      POSTING_ALERT_REJECTED_AFTER, POSTING_ALERT_PUB_ATTENTION, POSTING_ALERT_UNKNOWN_GAVE_UP,
                                      POSTING_ALERT_POST_MISSED, POSTING_ALERT_POST_FAILED, POSTING_ALERT_POST_GONE,
                                      POSTING_ALERT_NOT_SEEN, POSTING_ALERT_WEEK_CHANGED};
    notices_bench_open(&choose_bench);
    (void)notice_bench_event(1u, "Winter ball");
    for (uint8_t kind = 1u; kind < UINT8_MAX; kind++) {
        posting_alert_record record = *notices_bench_alert(&choose_bench, POSTING_ALERT_DRAFT_WAIT, NOTICES_BENCH_NOON);
        notices_class wanted = NOTICES_CLASS_DAILY;
        choose_bench.words.list.count = 0u;
        posting_view_bench_posts()->count = 0u;
        record.kind = kind;
        if (kind == POSTING_ALERT_WEEK_CHANGED) record.reason = 1u;
        if (kind == POSTING_ALERT_DESK_JOB || kind == POSTING_ALERT_STAFF_BOT) wanted = NOTICES_CLASS_NEVER;
        if (memchr(at_once, kind, sizeof at_once) != NULL) wanted = NOTICES_CLASS_AT_ONCE;
        CHECK_EQ_I64(test, class_at(&record, NOTICES_BENCH_NOON), wanted);
    }
}

static void t_notices_a_week_change_is_news_for_an_hour_and_of_its_own_brand(ctest_t *test) {
    posting_alert_record record;
    notices_bench_open(&choose_bench);
    record = *notices_bench_alert(&choose_bench, POSTING_ALERT_WEEK_CHANGED, NOTICES_BENCH_NOON);
    record.reason = 1u;
    CHECK_EQ_I64(test, class_at(&record, NOTICES_BENCH_NOON), NOTICES_CLASS_AT_ONCE);
    CHECK_EQ_I64(test, class_at(&record, NOTICES_BENCH_NOON + 3600), NOTICES_CLASS_DAILY);
    record.reason = 2u;
    CHECK_EQ_I64(test, class_at(&record, NOTICES_BENCH_NOON), NOTICES_CLASS_NEVER);
}

static void t_notices_a_near_deadline_goes_at_once(ctest_t *test) {
    posting_alert_record *draft;
    posting_alert_record *lost;
    int64_t limit = NOTICES_BENCH_NOON + 22 * 3600 + NOTICES_SOON_S;
    notices_bench_open(&choose_bench);
    draft = notices_bench_alert(&choose_bench, POSTING_ALERT_DRAFT_WAIT, NOTICES_BENCH_NOON);
    lost = notices_bench_alert(&choose_bench, POSTING_ALERT_APPROVAL_LOST, NOTICES_BENCH_NOON);
    (void)notice_bench_event(1u, "Winter ball");
    CHECK_EQ_I64(test, class_at(draft, NOTICE_BENCH_START_S - 3600), NOTICES_CLASS_AT_ONCE);
    CHECK_EQ_I64(test, class_at(draft, NOTICE_BENCH_START_S + 1), NOTICES_CLASS_DAILY);
    lost->due_utc = limit - 1;
    CHECK_EQ_I64(test, class_at(lost, NOTICES_BENCH_NOON), NOTICES_CLASS_AT_ONCE);
    lost->due_utc = limit;
    CHECK_EQ_I64(test, class_at(lost, NOTICES_BENCH_NOON), NOTICES_CLASS_DAILY);
    lost->due_utc = NOTICES_BENCH_NOON - 1;
    CHECK_EQ_I64(test, class_at(lost, NOTICES_BENCH_NOON), NOTICES_CLASS_DAILY);
}

static void t_notices_a_waiting_post_depends_on_its_reason(ctest_t *test) {
    posting_alert_record *wait;
    posting_alert_record *halted;
    notices_bench_open(&choose_bench);
    (void)notice_bench_event(1u, "Winter ball");
    wait = notices_bench_alert(&choose_bench, POSTING_ALERT_PUB_WAIT, NOTICES_BENCH_NOON);
    wait->reason = EDITORIAL_WAIT_UNKNOWN;
    CHECK_EQ_I64(test, class_at(wait, NOTICES_BENCH_NOON), NOTICES_CLASS_AT_ONCE);
    wait->reason = EDITORIAL_WAIT_AUTH_FAILED;
    CHECK_EQ_I64(test, class_at(wait, NOTICE_BENCH_START_S - 3600), NOTICES_CLASS_AT_ONCE);
    halted = notices_bench_alert(&choose_bench, POSTING_ALERT_CHANNEL_HALTED, NOTICES_BENCH_NOON);
    CHECK_EQ_I64(test, class_at(wait, NOTICE_BENCH_START_S - 3600), NOTICES_CLASS_DAILY);
    halted->channel = NOTICE_BENCH_CHANNEL + 1u;
    CHECK_EQ_I64(test, class_at(wait, NOTICE_BENCH_START_S - 3600), NOTICES_CLASS_AT_ONCE);
}

static void told_row(const posting_alert_record *record, int64_t told_utc) {
    notices_state *state = notices_bench_edit();
    state->told[0] = (editorial_notices_row){.kind = record->kind, .reason = record->reason, .opened_us = record->first_us,
                                             .told_us = told_utc * 1000000};
    memcpy(state->told[0].subject, record->subject, EDITORIAL_ID_BYTES);
    state->told_count = 1u;
}

static void t_notices_told_means_same_cause_and_opening(ctest_t *test) {
    posting_alert_record *record;
    notices_bench_open(&choose_bench);
    record = notices_bench_alert(&choose_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    CHECK(test, !notices_is_told(notices_bench_state(), record));
    told_row(record, NOTICES_BENCH_NOON + 120);
    CHECK(test, notices_is_told(notices_bench_state(), record));
    record->reason += 1u;
    CHECK(test, !notices_is_told(notices_bench_state(), record));
    CHECK_EQ_I64(test, class_at(record, NOTICES_BENCH_NOON + 600), NOTICES_CLASS_AT_ONCE);
    record->first_us += 1;
    CHECK_EQ_I64(test, class_at(record, NOTICES_BENCH_NOON + 600), NOTICES_CLASS_DAILY);
    CHECK_EQ_I64(test, class_at(record, NOTICES_BENCH_NOON + 120 + NOTICES_AGAIN_S), NOTICES_CLASS_AT_ONCE);
}

static void t_notices_book_keeps_open_rows_and_recent_ones(ctest_t *test) {
    static editorial_notices_row rows[EDITORIAL_NOTICES_ROWS_MAX];
    static const notice_words_list none;
    posting_alert_record *record;
    notices_facts facts;
    notices_bench_open(&choose_bench);
    record = notices_bench_alert(&choose_bench, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    told_row(record, NOTICES_BENCH_NOON);
    facts = notices_bench_facts(NOTICES_BENCH_NOON + NOTICES_AGAIN_S);
    CHECK_EQ_U64(test, notices_rows(&facts, &none, rows), 1u);
    record->active = 0u;
    CHECK_EQ_U64(test, notices_rows(&facts, &none, rows), 0u);
    facts.now_us -= 1;
    CHECK_EQ_U64(test, notices_rows(&facts, &none, rows), 1u);
}

CTEST_SUITE("notices_choose",
            {"a_week_change_is_news_for_an_hour_and_of_its_own_brand",
             t_notices_a_week_change_is_news_for_an_hour_and_of_its_own_brand},
            {"every_kind_has_its_class", t_notices_every_kind_has_its_class},
            {"a_near_deadline_goes_at_once", t_notices_a_near_deadline_goes_at_once},
            {"a_waiting_post_depends_on_its_reason", t_notices_a_waiting_post_depends_on_its_reason},
            {"told_means_same_cause_and_opening", t_notices_told_means_same_cause_and_opening},
            {"book_keeps_open_rows_and_recent_ones", t_notices_book_keeps_open_rows_and_recent_ones})
