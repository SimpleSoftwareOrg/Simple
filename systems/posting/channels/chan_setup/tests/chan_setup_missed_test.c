#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/src/chan_setup_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { MISSED_COUNT_NOW = 1800000000, MISSED_COUNT_DAY = 86400 };

static posting_content_state missed_count_state;

static posting_content_post *missed_count_post(uint32_t slot, int64_t start_after_s) {
    posting_content_post *post = &missed_count_state.posts[slot];
    post->used = 1u;
    post->missed = 1u;
    post->channel = 3u;
    post->state = EDITORIAL_POST_SCHEDULED_STATE;
    post->event_id[0] = 1u;
    memcpy(post->event_id + 1, &slot, sizeof slot);
    post->event_start_utc = MISSED_COUNT_NOW + start_after_s;
    return post;
}

static uint32_t missed_count_of(uint8_t channel) {
    chan_setup_facts facts = {.content = &missed_count_state, .now_utc = MISSED_COUNT_NOW};
    return chan_setup_missed_count(&facts, channel);
}

static void t_missed_count_leaves_out_events_that_are_over(ctest_t *test) {
    memset(&missed_count_state, 0, sizeof missed_count_state);
    (void)missed_count_post(0u, MISSED_COUNT_DAY);
    (void)missed_count_post(1u, 1 - MISSED_COUNT_DAY);
    (void)missed_count_post(2u, -MISSED_COUNT_DAY);
    (void)missed_count_post(3u, -MISSED_COUNT_NOW);
    CHECK_EQ_U64(test, missed_count_of(3u), 3);
    CHECK_EQ_U64(test, missed_count_of(4u), 0);
    missed_count_state.posts[0].state = EDITORIAL_POST_WITHDRAWN_STATE;
    missed_count_state.posts[1].missed = 0u;
    CHECK_EQ_U64(test, missed_count_of(3u), 1);
}

static void t_missed_count_asks_the_calendar(ctest_t *test) {
    posting_content_event *event = &missed_count_state.events[5];
    memset(&missed_count_state, 0, sizeof missed_count_state);
    memcpy(event->event_id, missed_count_post(0u, -3 * MISSED_COUNT_DAY)->event_id, sizeof event->event_id);
    CHECK_EQ_U64(test, missed_count_of(3u), 0);
    event->used = 1u;
    event->has_core = 1u;
    event->start_utc = MISSED_COUNT_NOW - 60;
    event->end_utc = MISSED_COUNT_NOW + 1;
    CHECK_EQ_U64(test, missed_count_of(3u), 1);
    event->end_utc = MISSED_COUNT_NOW;
    CHECK_EQ_U64(test, missed_count_of(3u), 0);
}

static void t_missed_count_keeps_a_post_without_an_event(ctest_t *test) {
    memset(&missed_count_state, 0, sizeof missed_count_state);
    posting_approval_mark_no_event(missed_count_post(0u, -3 * MISSED_COUNT_DAY)->event_id);
    CHECK_EQ_U64(test, missed_count_of(3u), 1);
}

CTEST_SUITE("chan_setup_missed",
            {"keeps_a_post_without_an_event", t_missed_count_keeps_a_post_without_an_event},
            {"leaves_out_events_that_are_over", t_missed_count_leaves_out_events_that_are_over},
            {"asks_the_calendar", t_missed_count_asks_the_calendar})
