#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_when_bench.h"

static const rules_cadence_set WHEN_WORDS_RHYTHM = {.lead_s = 86400, .max_per_day = 1,
                                                    .channel = POSTING_ASK_WHEN_BENCH_CHANNEL, .pref_hour = 18};

static void open_with_rhythm(ctest_t *test) {
    posting_ask_when_bench_open();
    CHECK(test, posting_ask_when_bench_rhythm(&WHEN_WORDS_RHYTHM));
}

static void check_words(ctest_t *test, uint8_t form, const char *local, const char *expected) {
    posting_when_answer answer = posting_ask_when_bench_choose(form, local);
    CHECK_EQ_STR(test, posting_ask_when_bench_say(&answer, EDITORIAL_MODE_API), expected);
}

static void t_planned_post_in_words(ctest_t *test) {
    posting_when_answer answer;
    open_with_rhythm(test);
    check_words(test, POSTING_WHEN_FORM_RHYTHM, "",
                "The post for \"Jazz Night\" goes out on Notice board: Thursday, 11 June 2026 at 18:00 venue time"
                " (due_utc 1781190000). The channel's rhythm gives this time. To change it, call schedule with at"
                " \"YYYY-MM-DD HH:MM\"; to stop it, call withdraw.");
    check_words(test, POSTING_WHEN_FORM_NOW, "",
                "The post for \"Jazz Night\" goes out now on Notice board: Wednesday, 10 June 2026 at 12:00 venue time"
                " (due_utc 1781082000). Call show to see how it went.");
    answer = posting_ask_when_bench_choose(POSTING_WHEN_FORM_RHYTHM, "");
    CHECK_EQ_STR(test, posting_ask_when_bench_say(&answer, EDITORIAL_MODE_MANUAL),
                 "The post for \"Jazz Night\" is ready for a person to post by hand on Notice board: Thursday, 11 June"
                 " 2026 at 18:00 venue time (due_utc 1781190000). The channel's rhythm gives this time. To change it,"
                 " call schedule with at \"YYYY-MM-DD HH:MM\"; to stop it, call withdraw.");
}

static void t_late_approval_in_words(ctest_t *test) {
    open_with_rhythm(test);
    posting_ask_when_bench_set_now(posting_ask_when_bench_utc(2026, 6, 11, 1600u));
    check_words(test, POSTING_WHEN_FORM_RHYTHM, "",
                "Not planned: the rhythm of Notice board gives no free time before the start on Friday, 12 June 2026 at"
                " 22:00. Say when yourself with at \"YYYY-MM-DD HH:MM\". The nearest time that works is Friday, 12 June"
                " 2026 at 18:00: call schedule with at \"2026-06-12 18:00\". To send it right away, call schedule with"
                " at \"now\".");
}

static void t_refused_times_name_the_cause(ctest_t *test) {
    open_with_rhythm(test);
    check_words(test, POSTING_WHEN_FORM_LOCAL, "2026-06-10 11:00",
                "Not planned: Wednesday, 10 June 2026 at 11:00 is already over. The nearest time that works is Wednesday,"
                " 10 June 2026 at 18:00: call schedule with at \"2026-06-10 18:00\". To send it right away, call schedule"
                " with at \"now\".");
    check_words(test, POSTING_WHEN_FORM_LOCAL, "2026-06-13 11:00",
                "Not planned: what this post is about starts before that, on Friday, 12 June 2026 at 22:00. The nearest"
                " time that works is Friday, 12 June 2026 at 18:00: call schedule with at \"2026-06-12 18:00\".");
    CHECK(test, posting_ask_when_bench_quiet_date(2026, 6, 11));
    check_words(test, POSTING_WHEN_FORM_LOCAL, "2026-06-11 11:00",
                "Not planned: Thursday, 11 June 2026 is a quiet day for Notice board. The nearest time that works is"
                " Friday, 12 June 2026 at 18:00: call schedule with at \"2026-06-12 18:00\".");
}

static void t_full_day_in_words(ctest_t *test) {
    posting_ask_when_bench_post taken = {.due_utc = posting_ask_when_bench_utc(2026, 6, 11, 1500u), .post_tag = 2u,
                                     .event_tag = 2u, .channel = POSTING_ASK_WHEN_BENCH_CHANNEL,
                                     .state = EDITORIAL_POST_SCHEDULED_STATE};
    open_with_rhythm(test);
    CHECK(test, posting_ask_when_bench_add_post(&taken));
    check_words(test, POSTING_WHEN_FORM_LOCAL, "2026-06-11 11:00",
                "Not planned: Notice board already has 1 post on Thursday, 11 June 2026, and its limit is 1 a day. The"
                " nearest time that works is Friday, 12 June 2026 at 18:00: call schedule with at \"2026-06-12 18:00\"."
                " An owner can change the limit in the channel's rhythm (rule_set, kind cadence).");
}

static void t_clock_changes_in_words(ctest_t *test) {
    open_with_rhythm(test);
    posting_ask_when_bench_entry()->event_start_utc = posting_ask_when_bench_utc(2026, 3, 30, 1800u);
    posting_ask_when_bench_set_now(posting_ask_when_bench_utc(2026, 3, 27, 900u));
    check_words(test, POSTING_WHEN_FORM_LOCAL, "2026-03-29 03:30",
                "Not planned: this hour does not exist on Sunday, 29 March 2026, because the clocks go forward. Call"
                " schedule with due_utc 1774744200 (Sunday, 29 March 2026 at 02:30) for the earlier one, or with due_utc"
                " 1774747800 (Sunday, 29 March 2026 at 04:30) for the later one.");
    posting_ask_when_bench_entry()->event_start_utc = posting_ask_when_bench_utc(2026, 10, 26, 1800u);
    posting_ask_when_bench_set_now(posting_ask_when_bench_utc(2026, 10, 25, 45u));
    check_words(test, POSTING_WHEN_FORM_LOCAL, "2026-10-25 03:30",
                "Not planned: this hour comes twice on Sunday, 25 October 2026, because the clocks go back. Call schedule"
                " with due_utc 1792888200 (Sunday, 25 October 2026 at 03:30, already over) for the earlier one, or with"
                " due_utc 1792891800 (Sunday, 25 October 2026 at 03:30) for the later one.");
}

static void t_missing_settings_in_words(ctest_t *test) {
    posting_ask_when_bench_open();
    check_words(test, POSTING_WHEN_FORM_RHYTHM, "",
                "Not planned: Notice board has no rhythm, so say when: call schedule with at \"YYYY-MM-DD HH:MM\". An"
                " owner sets a rhythm with rule_set, kind cadence. To send it right away, call schedule with at \"now\".");
    check_words(test, POSTING_WHEN_FORM_LOCAL, "soon",
                "Refused: at must be a real date and time of the venue, written \"YYYY-MM-DD HH:MM\", or \"now\".");
    posting_ask_when_bench_forget_now();
    check_words(test, POSTING_WHEN_FORM_NOW, "",
                "Not planned: the server does not know the time yet. Try again in a minute.");
    posting_ask_when_bench_rules()->zone_set = 0u;
    check_words(test, POSTING_WHEN_FORM_NOW, "",
                "Not planned: the venue's time zone is not set. An owner sets it with rule_set, kind zone; until then only"
                " due_utc works.");
}

static void t_utc_form_says_when_it_is_over(ctest_t *test) {
    posting_when_answer answer = {.now_utc = 1781082000, .form = POSTING_WHEN_FORM_UTC};
    posting_ask_when_bench_open();
    answer.due = posting_ask_when_moment(posting_ask_when_bench_rules(), 1781078400);
    CHECK_EQ_STR(test, posting_ask_when_bench_say(&answer, EDITORIAL_MODE_API),
                 "The post for \"Jazz Night\" goes out on Notice board: Wednesday, 10 June 2026 at 11:00 venue time"
                 " (due_utc 1781078400). That time is already over: it goes out at once, or not at all when it is later"
                 " than the limit for late posts.");
}

CTEST_SUITE("posting_ask_when_words",
            {"planned_post_in_words", t_planned_post_in_words},
            {"late_approval_in_words", t_late_approval_in_words},
            {"refused_times_name_the_cause", t_refused_times_name_the_cause},
            {"full_day_in_words", t_full_day_in_words},
            {"clock_changes_in_words", t_clock_changes_in_words},
            {"missing_settings_in_words", t_missing_settings_in_words},
            {"utc_form_says_when_it_is_over", t_utc_form_says_when_it_is_over})
