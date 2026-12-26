#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/missed_words/missed_words.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

static char missed_words_text[512];

static posting_view_buf missed_words_open(void) {
    memset(missed_words_text, 0, sizeof missed_words_text);
    return (posting_view_buf){.data = missed_words_text, .cap = sizeof missed_words_text - 1u};
}

static void missed_words_expect(ctest_t *test, uint8_t cause, const char *words) {
    posting_view_buf buf = missed_words_open();
    missed_words_why(&buf, cause, 3600u);
    CHECK_EQ_STR(test, missed_words_text, words);
}

static void t_missed_words_name_each_cause(ctest_t *test) {
    missed_words_expect(test, MISSED_WORDS_SERVER_DOWN, "the server was not running; it was more than 1 h late");
    missed_words_expect(test, MISSED_WORDS_LATE, "it was more than 1 h late");
    missed_words_expect(test, MISSED_WORDS_CHANNEL_OFF, "the channel was switched off; it was more than 1 h late");
    missed_words_expect(test, MISSED_WORDS_CHANNEL_STOPPED,
                        "the channel had stopped after a failure; it was more than 1 h late");
    missed_words_expect(test, MISSED_WORDS_BY_HAND, "its time came while the channel was worked by hand");
    missed_words_expect(test, 0u, "it was more than 1 h late");
    missed_words_expect(test, 255u, "it was more than 1 h late");
}

static void missed_words_expect_old(ctest_t *test, uint32_t count, uint32_t ahead, const char *words) {
    missed_words_old old = {.count = count, .ahead = ahead, .channel = 3u};
    posting_view_buf buf = missed_words_open();
    missed_words_not_sent(&buf, &old);
    CHECK_EQ_STR(test, missed_words_text, words);
}

static void t_missed_words_count_the_old_posts(ctest_t *test) {
    missed_words_expect_old(test, 7u, 0u,
                            "alert kind=posts_not_sent channel=3 severity=info count=7 reason=7 approved posts were not sent,"
                            " because the channel was switched off at the planned time action=none do=nothing, the events have"
                            " begun or are over\n");
    missed_words_expect_old(test, 1u, 1u,
                            "alert kind=posts_not_sent channel=3 severity=info count=1 reason=1 approved post was not sent,"
                            " because the channel was switched off at the planned time action=waiting do=look at waiting, 1"
                            " can still be scheduled again\n");
}

static void t_missed_words_count_the_held_posts(ctest_t *test) {
    missed_words_held held = {.count = 2u, .ahead = 1u, .channel = 3u};
    posting_view_buf buf = missed_words_open();
    missed_words_too_late(&buf, &held);
    CHECK_EQ_STR(test, missed_words_text,
                 "alert kind=posts_held channel=3 severity=info count=2 reason=2 approved posts are too late to go out by now, because the"
                 " channel is switched off action=waiting do=look at waiting and withdraw what is no longer wanted; 1 can still go out: let"
                 " the channel run again and then schedule it for a new time\n");
    held = (missed_words_held){.count = 1u, .channel = 3u, .is_disabled = true};
    buf = missed_words_open();
    missed_words_too_late(&buf, &held);
    CHECK_EQ_STR(test, missed_words_text,
                 "alert kind=posts_held channel=3 severity=info count=1 reason=1 approved post is too late to go out by now, because the"
                 " channel is disabled action=waiting do=look at waiting and withdraw what is no longer wanted\n");
}

static void t_missed_words_have_no_step_after_the_start(ctest_t *test) {
    CHECK(test, missed_words_over(POSTING_PHASE_AHEAD) == NULL);
    CHECK_EQ_STR(test, missed_words_over(POSTING_PHASE_BEGUN), "the event has begun, nothing to do");
    CHECK_EQ_STR(test, missed_words_over(POSTING_PHASE_OVER), "the event is over, nothing to do");
    CHECK_EQ_STR(test, missed_words_unclear(false), "look whether this post is online and call resolve");
    CHECK_EQ_STR(test, missed_words_unclear(true), "nothing yet: Simple is still looking whether the post is online");
}

CTEST_SUITE("missed_words",
            {"name_each_cause", t_missed_words_name_each_cause},
            {"count_the_old_posts", t_missed_words_count_the_old_posts},
            {"count_the_held_posts", t_missed_words_count_the_held_posts},
            {"have_no_step_after_the_start", t_missed_words_have_no_step_after_the_start})
