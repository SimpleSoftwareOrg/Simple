#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/notice_setup/tests/notice_setup_bench.h"

static notice_setup_bench setup_bench;

static bool says(const char *words) { return strstr(setup_bench.reply, words) != NULL; }

static void t_notice_setup_shows_the_settings(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK_EQ_STR(test, setup_bench.reply,
                 "Messages about alerts are off: nothing is sent to a chat.\n"
                 "Daily message at 10:00. Quiet from 23:00 until 09:00: nothing goes out then, urgent alerts wait too.\n"
                 "No message was written yet.\nNothing new to tell now.\n");
    CHECK_EQ_U64(test, setup_bench.sets, 0u);
    CHECK_EQ_U64(test, setup_bench.audits, 1u);
    CHECK_EQ_U64(test, setup_bench.is_error, 0u);
}

static void t_notice_setup_shows_the_next_message(ctest_t *test) {
    const posting_view_facts facts = notice_bench_facts();
    static char wanted[NOTICE_WORDS_TEXT_MAX + 1];
    posting_view_buf text = {.data = wanted, .cap = NOTICE_WORDS_TEXT_MAX};
    setup_bench_open(&setup_bench);
    (void)notice_bench_event(1u, "Winter ball");
    (void)notices_bench_alert(&setup_bench.notices, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    notice_words_write(&text, &facts, &setup_bench.notices.words.list, &setup_bench.notices.words.room);
    wanted[text.used] = '\0';
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("The next message would say:\n") && says("Winter ball") && says(wanted));
}

static void t_notice_setup_previews_what_alerts_shows(ctest_t *test) {
    posting_content_event *event;
    setup_bench_open(&setup_bench);
    event = notice_bench_event(1u, "Winter ball");
    event->start_utc = NOTICES_BENCH_NOON - 7200;
    event->end_utc = NOTICES_BENCH_NOON - 3600;
    (void)notices_bench_alert(&setup_bench.notices, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON - 60);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("Nothing new to tell now.\n"));
}

static void t_notice_setup_sets_the_times(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"daily\":\"08:30\",\"quiet_to\":\"07:00\"}", 1u);
    CHECK_EQ_U64(test, setup_bench.sets, 1u);
    CHECK_EQ_U64(test, setup_bench.set.daily_min, 510u);
    CHECK_EQ_U64(test, setup_bench.set.quiet_from_min, 1380u);
    CHECK_EQ_U64(test, setup_bench.set.quiet_to_min, 420u);
    CHECK_EQ_U64(test, setup_bench.set.enabled, 0u);
    CHECK_EQ_U64(test, setup_bench.set.person, 1u);
    CHECK_EQ_I64(test, setup_bench.set.chat_id, 0);
    CHECK(test, says("Daily message at 08:30. Quiet from 23:00 until 07:00"));
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"quiet_from\":\"00:00\",\"quiet_to\":\"00:00\"}", 1u);
    CHECK(test, says("No quiet hours."));
}

static void t_notice_setup_refuses_wrong_words(ctest_t *test) {
    static const char *const wrong[] = {
        "{\"kind\":\"notices\",\"daily\":\"8:30\"}", "{\"kind\":\"notices\",\"daily\":\"24:00\"}",
        "{\"kind\":\"notices\",\"daily\":\"08:60\"}", "{\"kind\":\"notices\",\"daily\":830}",
        "{\"kind\":\"notices\",\"daily\":\"02:00\"}", "{\"kind\":\"notices\",\"quiet_to\":\"11:00\"}",
        "{\"kind\":\"notices\",\"chat_id\":-1001}", "{\"kind\":\"notices\",\"enabled\":true}",
    };
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        setup_bench_open(&setup_bench);
        setup_bench_ask(&setup_bench, wrong[index], 1u);
        CHECK_EQ_U64(test, setup_bench.sets, 0u);
        CHECK_EQ_U64(test, setup_bench.audits, 1u);
        CHECK_EQ_U64(test, setup_bench.is_error, 1u);
        CHECK_EQ_U64(test, setup_bench.outcome, EDITORIAL_SETUP_OUTCOME_INVALID);
        CHECK(test, says("Refused: "));
    }
}

static void t_notice_setup_is_for_owners(ctest_t *test) {
    setup_bench_open(&setup_bench);
    (void)notices_bench_alert(&setup_bench.notices, POSTING_ALERT_POST_FAILED, NOTICES_BENCH_NOON);
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\",\"daily\":\"08:30\"}", 2u);
    CHECK_EQ_U64(test, setup_bench.sets, 0u);
    CHECK_EQ_U64(test, setup_bench.outcome, EDITORIAL_SETUP_OUTCOME_REFUSED);
    CHECK_EQ_STR(test, setup_bench.reply, "Refused: only an active owner may use posting setup actions.\n");
}

static void t_notice_setup_leaves_other_kinds_alone(ctest_t *test) {
    setup_bench_open(&setup_bench);
    setup_bench_ask(&setup_bench, "{\"kind\":\"zone\"}", 1u);
    CHECK_EQ_U64(test, setup_bench.replies + setup_bench.audits + setup_bench.sets, 0u);
    setup_bench_ask(&setup_bench, "{}", 1u);
    CHECK_EQ_U64(test, setup_bench.replies + setup_bench.audits + setup_bench.sets, 0u);
}

static void t_notice_setup_says_what_is_missing(ctest_t *test) {
    setup_bench_open(&setup_bench);
    posting_view_bench_rules()->zone_set = 0u;
    notices_bench_access()->approvers[0].enabled = 0u;
    setup_bench_ask(&setup_bench, "{\"kind\":\"notices\"}", 1u);
    CHECK(test, says("The time zone is not set (kind zone)") && says("Nobody may approve posts yet"));
}

CTEST_SUITE("notice_setup",
            {"shows_the_settings", t_notice_setup_shows_the_settings},
            {"shows_the_next_message", t_notice_setup_shows_the_next_message},
            {"previews_what_alerts_shows", t_notice_setup_previews_what_alerts_shows},
            {"sets_the_times", t_notice_setup_sets_the_times},
            {"refuses_wrong_words", t_notice_setup_refuses_wrong_words},
            {"is_for_owners", t_notice_setup_is_for_owners},
            {"leaves_other_kinds_alone", t_notice_setup_leaves_other_kinds_alone},
            {"says_what_is_missing", t_notice_setup_says_what_is_missing})
