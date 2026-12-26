#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

static posting_view_bench view_words_bench;
static const char *const VIEW_WORDS_PLAIN =
    "Scheduled post 10000000000000000000000000000001 revision=2 ch=3 due_utc=1800115200\n";

static editorial_posting_answered view_words_answer(uint8_t action, uint8_t reason) {
    editorial_posting_answered ans = {.call = {.ticket = {.conn = 1, .person = 1, .caller = 1},
                                               .address = {.system = 1, .slot = 1}},
                                      .period_from_utc = 1800115200, .action = action, .reason = reason,
                                      .outcome = reason == 0u ? POSTING_OUTCOME_OK : POSTING_OUTCOME_REFUSED,
                                      .revision = 2, .count = 3};
    posting_view_bench_id(ans.post_id, 0x10u, 1u);
    return ans;
}

static void view_words_check(ctest_t *test, editorial_posting_answered *ans, const char *tail, const char *expected) {
    ans->tail_bytes = (uint16_t)strlen(tail);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_words_bench, ans, tail, ans->tail_bytes), EVTEST_OK);
    CHECK_EQ_STR(test, view_words_bench.rendered, expected);
}

static void t_view_words_of_an_accepted_schedule(ctest_t *test) {
    editorial_posting_answered ans = view_words_answer(POSTING_TOOL_SCHEDULE, POSTING_REASON_OK);
    CHECK(test, posting_view_bench_open(&view_words_bench));
    view_words_check(test, &ans, "This post goes out on \"Board\".",
                     "This post goes out on \"Board\".\n"
                     "Scheduled post 10000000000000000000000000000001 revision=2 ch=3 due_utc=1800115200\n");
    CHECK_EQ_U64(test, view_words_bench.is_error, 0);
    view_words_check(test, &ans, "", VIEW_WORDS_PLAIN);
}

static void t_view_words_of_a_refusal(ctest_t *test) {
    editorial_posting_answered ans = view_words_answer(POSTING_TOOL_SCHEDULE, POSTING_REASON_TIME_REFUSED);
    CHECK(test, posting_view_bench_open(&view_words_bench));
    view_words_check(test, &ans, "Not planned: this day is quiet.", "Not planned: this day is quiet.\n");
    CHECK_EQ_U64(test, view_words_bench.is_error, 1);
    view_words_check(test, &ans, "", "Refused: the post cannot go out at this time.\n");
}

static void t_view_words_of_an_unknown_reason(ctest_t *test) {
    editorial_posting_answered ans = view_words_answer(POSTING_TOOL_SCHEDULE, POSTING_REASON_MAX);
    CHECK(test, posting_view_bench_open(&view_words_bench));
    view_words_check(test, &ans, "", "Refused: unknown reason 63.\n");
    CHECK_EQ_U64(test, view_words_bench.is_error, 1);
}

static void t_view_words_of_an_edit(ctest_t *test) {
    static const char HASH[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char CHANGED[] = "changed: 1 tab became a space.\nThe text as stored:\nDoors 22:00\nnow";
    editorial_posting_answered ans = view_words_answer(POSTING_TOOL_EDIT, POSTING_REASON_OK);
    CHECK(test, posting_view_bench_open(&view_words_bench));
    ans.has_blob = 1u;
    view_words_check(test, &ans, HASH,
                     "Edited post 10000000000000000000000000000001 revision=2 text_blob="
                     "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa bytes=3\n"
                     "Nothing goes out before it is approved: call show, then approve.\n");
    ans.has_blob = 0u;
    CHECK_EQ_U64(test, sizeof CHANGED - 1u, 66u);
    view_words_check(test, &ans, CHANGED,
                     "Edited post 10000000000000000000000000000001 revision=2\n"
                     "Nothing goes out before it is approved: call show, then approve.\n"
                     "changed: 1 tab became a space.\nThe text as stored:\nDoors 22:00\nnow");
    view_words_check(test, &ans, CHANGED + 2,
                     "Edited post 10000000000000000000000000000001 revision=2\n"
                     "Nothing goes out before it is approved: call show, then approve.\n"
                     "anged: 1 tab became a space.\nThe text as stored:\nDoors 22:00\nnow");
    CHECK_EQ_U64(test, view_words_bench.is_error, 0);
}

static void t_view_words_of_missing_pictures(ctest_t *test) {
    editorial_posting_answered ans = view_words_answer(POSTING_TOOL_APPROVE_PERIOD, POSTING_REASON_OK);
    const char *tail = "10000000000000000000000000000001 0 53 1 3\n10000000000000000000000000000002 0 53 0 1\n";
    CHECK(test, posting_view_bench_open(&view_words_bench));
    ans.refused_count = 2u;
    ans.tail_bytes = (uint16_t)strlen(tail);
    CHECK_EQ_I64(test, posting_view_bench_render(&view_words_bench, &ans, tail, ans.tail_bytes), EVTEST_OK);
    CHECK(test, strstr(view_words_bench.rendered,
                       "1 refused: the post has 1 picture, but its channel needs at least 3.\n") != NULL);
    CHECK(test, strstr(view_words_bench.rendered,
                       "2 refused: the post has 0 pictures, but its channel needs at least 1.\n") != NULL);
}

CTEST_SUITE("posting_view_words",
            {"of_an_accepted_schedule", t_view_words_of_an_accepted_schedule},
            {"of_a_refusal", t_view_words_of_a_refusal},
            {"of_an_unknown_reason", t_view_words_of_an_unknown_reason},
            {"of_an_edit", t_view_words_of_an_edit},
            {"of_missing_pictures", t_view_words_of_missing_pictures})
