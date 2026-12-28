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

static void missed_words_expect_held(ctest_t *test, const missed_words_held *held, const char *words) {
    posting_view_buf buf = missed_words_open();
    missed_words_too_late(&buf, held);
    CHECK_EQ_STR(test, missed_words_text, words);
}

static void t_missed_words_count_waiting_and_edits(ctest_t *test) {
    missed_words_held one_wait = {.count = 1u, .waiting = 1u, .channel = 2u};
    missed_words_held two_wait = {.count = 2u, .waiting = 2u, .channel = 2u, .is_disabled = true};
    missed_words_held one_edit = {.count = 1u, .edits = 1u, .channel = 2u};
    missed_words_held both = {.count = 2u, .waiting = 1u, .edits = 1u, .channel = 2u};
    missed_words_expect_held(test, &one_wait,
                             "alert kind=posts_held channel=2 severity=info count=1 reason=1 approved post waits since its"
                             " planned time and can still go out by itself, because the channel is switched off"
                             " action=switch_set channel=2 do=switch publishing on with switch_set\n");
    missed_words_expect_held(test, &two_wait,
                             "alert kind=posts_held channel=2 severity=info count=2 reason=2 approved posts wait since their"
                             " planned time and can still go out by themselves, because the channel is disabled"
                             " action=channel_set channel=2 do=switch the channel on in its settings\n");
    missed_words_expect_held(test, &one_edit,
                             "alert kind=posts_held channel=2 severity=info count=1 reason=1 approved correction waits,"
                             " because the channel is switched off action=switch_set channel=2 do=switch publishing on with"
                             " switch_set\n");
    missed_words_expect_held(test, &both,
                             "alert kind=posts_held channel=2 severity=info count=2 reason=1 approved post waits since its"
                             " planned time and can still go out by itself and 1 correction, because the channel is switched"
                             " off action=switch_set channel=2 do=switch publishing on with switch_set\n");
}

static void t_missed_words_count_mixed_and_no_key(ctest_t *test) {
    missed_words_held mixed = {.count = 3u, .waiting = 1u, .late = 1u, .ahead = 1u, .edits = 1u, .channel = 4u};
    missed_words_held no_key = {.count = 2u, .edits = 2u, .channel = 4u, .no_key = true};
    missed_words_expect_held(test, &mixed,
                             "alert kind=posts_held channel=4 severity=info count=3 reason=1 approved post waits since its"
                             " planned time and can still go out by itself, and 1 approved post is too late to go out by now"
                             " and 1 correction, because the channel is switched off action=switch_set channel=4 do=switch"
                             " publishing on with switch_set; look at waiting and withdraw what is no longer wanted; 1 can"
                             " still go out: let the channel run again and then schedule it for a new time\n");
    missed_words_expect_held(test, &no_key,
                             "alert kind=posts_held channel=4 severity=info count=2 reason=2 approved corrections wait,"
                             " because the key of this channel is missing on the server action=show channel=4 do=put the"
                             " key for this channel in place on the server\n");
}

static void t_missed_words_have_no_step_after_the_start(ctest_t *test) {
    CHECK(test, missed_words_over(POSTING_PHASE_AHEAD) == NULL);
    CHECK_EQ_STR(test, missed_words_over(POSTING_PHASE_BEGUN), "the event has begun, nothing to do");
    CHECK_EQ_STR(test, missed_words_over(POSTING_PHASE_OVER), "the event is over, nothing to do");
    CHECK_EQ_STR(test, missed_words_unclear(false), "look whether this post is online and call resolve");
    CHECK_EQ_STR(test, missed_words_unclear(true), "nothing yet: Simple is still looking whether the post is online");
}

static void t_missed_words_a_held_text_without_its_yes_is_no_promise(ctest_t *test) {
    missed_words_held alone = {.count = 1u, .refused = 1u, .channel = 2u, .no_key = true};
    missed_words_held beside = {.count = 3u, .edits = 1u, .refused = 2u, .channel = 2u};
    missed_words_expect_held(test, &alone,
                             "alert kind=posts_held channel=2 severity=info count=1 reason=1 approved text does not go out, also when the channel"
                             " runs again: it needs another text or a new yes action=waiting do=look at waiting and do what its row says\n");
    missed_words_expect_held(test, &beside,
                             "alert kind=posts_held channel=2 severity=info count=3 reason=1 approved correction waits, because the channel is"
                             " switched off; 2 approved texts do not go out, also when the channel runs again: they need another text or a new yes"
                             " action=switch_set channel=2 do=switch publishing on with switch_set; then look at waiting and do what its rows say\n");
}

static void t_missed_words_a_new_quiet_day_is_no_promise(ctest_t *test) {
    missed_words_held alone = {.count = 1u, .quiet = 1u, .channel = 2u, .is_disabled = true};
    missed_words_held beside = {.count = 4u, .waiting = 1u, .quiet = 2u, .by_hand = 1u, .channel = 2u};
    missed_words_expect_held(test, &alone,
                             "alert kind=posts_held channel=2 severity=info count=1 reason=1 approved post does not go out, also when the channel"
                             " runs again: today became a quiet day action=waiting do=look at waiting and do what its row says\n");
    missed_words_expect_held(test, &beside,
                             "alert kind=posts_held channel=2 severity=info count=4 reason=1 approved post waits since its planned time and can still"
                             " go out by itself, because the channel is switched off; 2 approved posts do not go out, also when the channel runs"
                             " again: today became a quiet day; 1 approved correction has to be made by hand in the channel"
                             " action=switch_set channel=2 do=switch publishing on with switch_set; then look at waiting and do what its rows say\n");
}

CTEST_SUITE("missed_words",
            {"a_new_quiet_day_is_no_promise", t_missed_words_a_new_quiet_day_is_no_promise},
            {"name_each_cause", t_missed_words_name_each_cause},
            {"count_the_old_posts", t_missed_words_count_the_old_posts},
            {"a_held_text_without_its_yes_is_no_promise", t_missed_words_a_held_text_without_its_yes_is_no_promise},
            {"count_the_held_posts", t_missed_words_count_the_held_posts},
            {"count_waiting_and_edits", t_missed_words_count_waiting_and_edits},
            {"count_mixed_and_no_key", t_missed_words_count_mixed_and_no_key},
            {"have_no_step_after_the_start", t_missed_words_have_no_step_after_the_start})
