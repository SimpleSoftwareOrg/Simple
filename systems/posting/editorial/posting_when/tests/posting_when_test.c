#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

static char when_words[4096];

static void t_when_only_the_exact_form_is_read(ctest_t *test) {
    static const char *const BAD[] = {"", "now ", "2026-06-11", "2026-06-11 18:0", "2026-06-11 18:000",
                                      "2026-06-11T18:00", "2026/06/11 18:00", "2026-06-11 24:00", "2026-06-11 18:60",
                                      "2026-06-11 -1:00", " 026-06-11 18:00", "2026-06-11 18.00", "2026-06-1x 18:00"};
    posting_when_moment moment;
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        CHECK(test, !posting_when_read(core_str_from_cstr(BAD[index]), &moment));
    }
    CHECK(test, posting_when_read(core_str_from_cstr("2028-02-29 23:59"), &moment));
    CHECK_EQ_U64(test, moment.year, 2028);
    CHECK_EQ_U64(test, moment.month, 2);
    CHECK_EQ_U64(test, moment.day, 29);
    CHECK_EQ_U64(test, moment.hour, 23);
    CHECK_EQ_U64(test, moment.minute, 59);
}

static const char *when_say(const posting_when_answer *answer, const posting_when_place *place) {
    posting_view_buf buf = {.data = when_words, .cap = sizeof when_words - 1u};
    posting_when_say(&buf, place, answer);
    when_words[buf.used] = '\0';
    return when_words;
}

static void t_when_a_place_without_names_is_a_number(ctest_t *test) {
    posting_when_place place = {.channel = 7u, .mode = EDITORIAL_MODE_API};
    posting_when_answer answer = {.due = {.utc = 1781190000, .year = 2026, .month = 6, .day = 11, .hour = 18,
                                          .weekday = 3, .is_local = 1},
                                  .now_utc = 1781190000, .outcome = POSTING_WHEN_OK, .form = POSTING_WHEN_FORM_NOW};
    CHECK_EQ_STR(test, when_say(&answer, &place),
                 "This post goes out now on channel 7: Thursday, 11 June 2026 at 18:00 venue time (due_utc 1781190000). Call"
                 " show to see how it went.");
    answer.outcome = POSTING_WHEN_TOO_MANY + 1u;
    CHECK_EQ_STR(test, when_say(&answer, &place), "");
}

static const char *when_plan(void (*put)(posting_view_buf *buf, const posting_when_plan *plan), const posting_when_plan *plan) {
    posting_view_buf buf = {.data = when_words, .cap = sizeof when_words - 1u};
    put(&buf, plan);
    when_words[buf.used] = '\0';
    return when_words;
}

static void t_when_a_row_names_the_time_in_short(ctest_t *test) {
    posting_when_plan plan = {.leaves = {.utc = 1800349200, .year = 2027, .month = 1, .day = 19, .hour = 12, .is_local = 1},
                              .whole_week = {.utc = 1800262800, .year = 2027, .month = 1, .day = 18, .hour = 12, .is_local = 1},
                              .kind = POSTING_WHEN_PLAN_HELD, .has_whole_week = 1u};
    CHECK_EQ_STR(test, when_plan(posting_when_put_row, &plan), "2027-01-18 12:00 with the whole week, at the latest 2027-01-19 12:00");
    plan.has_whole_week = 0u;
    CHECK_EQ_STR(test, when_plan(posting_when_put_row, &plan), "at the latest 2027-01-19 12:00");
    plan.kind = POSTING_WHEN_PLAN_RHYTHM;
    CHECK_EQ_STR(test, when_plan(posting_when_put_row, &plan), "2027-01-19 12:00");
    plan.kind = POSTING_WHEN_PLAN_NO_TIME;
    CHECK_EQ_STR(test, when_plan(posting_when_put_row, &plan), "no free time is left before the start");
}

static void t_when_a_plan_and_a_proposal_name_the_same_time(ctest_t *test) {
    posting_when_plan plan = {.leaves = {.utc = 1800349200, .year = 2027, .month = 1, .day = 19, .hour = 12, .weekday = 1, .is_local = 1},
                              .approved = 2u, .total = 3u, .kind = POSTING_WHEN_PLAN_TIME};
    CHECK_EQ_STR(test, when_plan(posting_when_put_plan, &plan), "planned for Tuesday, 19 January 2027 at 12:00");
    CHECK_EQ_STR(test, when_plan(posting_when_put_proposed, &plan), "Tuesday, 19 January 2027 at 12:00, when it is approved");
    plan.kind = POSTING_WHEN_PLAN_RHYTHM;
    CHECK_EQ_STR(test, when_plan(posting_when_put_proposed, &plan),
                 "Tuesday, 19 January 2027 at 12:00, when it is approved and then scheduled");
    plan.kind = POSTING_WHEN_PLAN_HELD;
    CHECK_EQ_STR(test, when_plan(posting_when_put_plan, &plan),
                 "held for the week's batch: 2 of 3 approved, goes out at the latest on Tuesday, 19 January 2027 at 12:00");
    CHECK_EQ_STR(test, when_plan(posting_when_put_proposed, &plan),
                 "with the week's batch, at the latest on Tuesday, 19 January 2027 at 12:00, when it is approved");
    plan.has_whole_week = 1u;
    plan.whole_week = plan.leaves;
    plan.whole_week.day = 18;
    plan.whole_week.weekday = 0;
    CHECK_EQ_STR(test, when_plan(posting_when_put_proposed, &plan),
                 "Monday, 18 January 2027 at 12:00, when the drafts of the whole week are approved; when only this one is approved,"
                 " with the week's batch, at the latest on Tuesday, 19 January 2027 at 12:00");
    plan.kind = POSTING_WHEN_PLAN_NO_TIME;
    CHECK(test, strstr(when_plan(posting_when_put_plan, &plan), "not planned: the week's batch is over") != NULL);
    CHECK_EQ_STR(test, when_plan(posting_when_put_proposed, &plan),
                 "no free time is left before the start; after the approval, call schedule with at \"now\"");
}

static void t_when_a_day_is_named_without_an_hour(ctest_t *test) {
    const posting_when_moment day = {.year = 2027, .month = 1, .day = 19, .hour = 12, .weekday = 1, .is_local = 1};
    posting_view_buf buf = {.data = when_words, .cap = sizeof when_words - 1u};
    posting_when_put_day(&buf, &day);
    when_words[buf.used] = '\0';
    CHECK_EQ_STR(test, when_words, "Tuesday, 19 January 2027");
}

static const char *when_closed(uint8_t way, uint8_t is_local) {
    const posting_when_moment live = {.utc = 1800354600, .year = 2027, .month = 1, .day = 19, .hour = 12, .weekday = 1, .is_local = is_local};
    posting_view_buf buf = {.data = when_words, .cap = sizeof when_words - 1u};
    posting_when_say_closed(&buf, way, &live);
    when_words[buf.used] = '\0';
    return when_words;
}

static void t_when_a_post_that_is_online_names_the_ways_on(ctest_t *test) {
    CHECK_EQ_STR(test, when_closed(POSTING_WHEN_CLOSED_ONLINE, 1u),
                 "Not planned: this post is online with this text since Tuesday, 19 January 2027 at 12:00, and a second one is not sent."
                 " To correct it call edit; to take it down call withdraw; for another post call compose.");
    CHECK_EQ_STR(test, when_closed(POSTING_WHEN_CLOSED_ONLINE, 0u),
                 "Not planned: this post is online with this text, and a second one is not sent. To correct it call edit; to take it down"
                 " call withdraw; for another post call compose.");
    CHECK(test, strstr(when_closed(POSTING_WHEN_CLOSED_SENT, 1u), "already handed over") != NULL);
    CHECK(test, strstr(when_closed(POSTING_WHEN_CLOSED_UNKNOWN, 1u), "does not take this post") != NULL);
}

CTEST_SUITE("posting_when",
            {"a_post_that_is_online_names_the_ways_on", t_when_a_post_that_is_online_names_the_ways_on},
            {"a_day_is_named_without_an_hour", t_when_a_day_is_named_without_an_hour},
            {"a_row_names_the_time_in_short", t_when_a_row_names_the_time_in_short},
            {"a_plan_and_a_proposal_name_the_same_time", t_when_a_plan_and_a_proposal_name_the_same_time},
            {"only_the_exact_form_is_read", t_when_only_the_exact_form_is_read},
            {"a_place_without_names_is_a_number", t_when_a_place_without_names_is_a_number})
