#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_out/posting_out.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { BUSY_START = 1800007200, BUSY_CHANNEL = 3, BUSY_BEFORE = BUSY_START - 60, BUSY_NO_PUB = 0 };

typedef struct busy_row {
    const char *what;
    uint8_t post_state;
    uint8_t pub_state;
    uint8_t wait_reason;
    uint8_t is_closed;
    uint32_t scheduled;
    uint32_t under_way;
    uint32_t live;
} busy_row;

static posting_content_state busy_state;
static const uint8_t BUSY_EVENT[CALENDAR_ID_BYTES] = {7};

static const busy_row BUSY_ROWS[] = {
    {.what = "draft", .post_state = EDITORIAL_POST_DRAFT},
    {.what = "approved", .post_state = EDITORIAL_POST_APPROVED_STATE},
    {.what = "waits for its time", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .scheduled = 1},
    {.what = "due", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_DUE_STATE, .under_way = 1},
    {.what = "in flight", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_IN_FLIGHT_STATE, .under_way = 1},
    {.what = "answer lost", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_UNKNOWN_STATE, .under_way = 1},
    {.what = "a person looks for a lost answer", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_WAITS_PERSON_STATE,
     .wait_reason = POSTING_BOOK_WAIT_UNKNOWN, .under_way = 1},
    {.what = "failed", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_FAILED_STATE},
    {.what = "live", .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE, .live = 1},
    {.what = "live, a new draft waits", .post_state = EDITORIAL_POST_DRAFT, .pub_state = EDITORIAL_PUB_LIVE_STATE, .live = 1},
    {.what = "taken down", .post_state = EDITORIAL_POST_WITHDRAWN_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE, .is_closed = 1}
};

static void busy_open(ctest_t *test, const busy_row *row) {
    editorial_post_drafted fact = {.post_id = {9}, .event_start_utc = BUSY_START, .revision = 1, .text_bytes = 4,
                                   .channel = BUSY_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    memset(&busy_state, 0, sizeof busy_state);
    memcpy(fact.event_id, BUSY_EVENT, sizeof fact.event_id);
    posting_event_times_tick(&busy_state.times, (int64_t)BUSY_BEFORE * 1000000);
    CHECK(test, posting_content_kit_event(&busy_state, BUSY_EVENT, BUSY_START));
    CHECK(test, posting_content_kit_post(&busy_state, &fact, "Text"));
    busy_state.posts[0].state = row->post_state;
    if (row->pub_state == BUSY_NO_PUB) return;
    busy_state.pubs[0] = (posting_content_pub){.pub_id = {5}, .post_id = {9}, .due_utc = 1, .revision = 1, .channel = BUSY_CHANNEL,
                                               .mode = EDITORIAL_MODE_API, .state = row->pub_state, .used = 1,
                                               .wait_reason = row->wait_reason, .is_closed = row->is_closed};
}

static void busy_expect(ctest_t *test, uint32_t scheduled, uint32_t under_way, uint32_t live) {
    posting_content_busy busy = posting_content_busy_of(&busy_state, BUSY_CHANNEL);
    CHECK_EQ_U64(test, busy.scheduled, scheduled);
    CHECK_EQ_U64(test, busy.under_way, under_way);
    CHECK_EQ_U64(test, busy.live, live);
    CHECK_EQ_U64(test, busy.first_post[0], scheduled + under_way + live > 0u ? 9u : 0u);
}

static void t_every_state_of_a_post_before_its_event(ctest_t *test) {
    for (size_t index = 0; index < sizeof BUSY_ROWS / sizeof BUSY_ROWS[0]; index++) {
        const busy_row *row = &BUSY_ROWS[index];
        posting_content_busy other;
        busy_open(test, row);
        busy_expect(test, row->scheduled, row->under_way, row->live);
        other = posting_content_busy_of(&busy_state, BUSY_CHANNEL + 1);
        CHECK_EQ_U64(test, other.scheduled + other.under_way + other.live, 0);
    }
}

static void t_after_the_event_only_what_is_under_way_counts(ctest_t *test) {
    for (size_t index = 0; index < sizeof BUSY_ROWS / sizeof BUSY_ROWS[0]; index++) {
        const busy_row *row = &BUSY_ROWS[index];
        busy_open(test, row);
        posting_event_times_tick(&busy_state.times, (int64_t)BUSY_START * 1000000);
        busy_expect(test, 0, row->under_way, 0);
    }
}

static void t_the_start_of_the_event_now_decides(ctest_t *test) {
    const busy_row live = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE};
    busy_open(test, &live);
    busy_state.events[0].start_utc = BUSY_START + 3600;
    posting_event_times_tick(&busy_state.times, (int64_t)BUSY_START * 1000000);
    busy_expect(test, 0, 0, 1);
    busy_state.events[0].used = 0;
    busy_expect(test, 0, 0, 0);
}

static void t_two_revisions_online_are_one_message(ctest_t *test) {
    const busy_row live = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE};
    busy_open(test, &live);
    busy_state.pubs[1] = busy_state.pubs[0];
    busy_state.pubs[1].pub_id[0] = 6;
    busy_state.pubs[1].revision = 2;
    busy_expect(test, 0, 0, 1);
}

static void t_a_written_post_is_live_until_it_is_taken_down(ctest_t *test) {
    const busy_row live = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE};
    busy_open(test, &live);
    memset(busy_state.posts[0].event_id, 0, sizeof busy_state.posts[0].event_id);
    busy_state.posts[0].event_start_utc = 0;
    posting_event_times_tick(&busy_state.times, (int64_t)(BUSY_START + 86400) * 1000000);
    busy_expect(test, 0, 0, 1);
    busy_state.pubs[0].is_closed = 1;
    busy_expect(test, 0, 0, 0);
    CHECK_EQ_U64(test, posting_content_busy_of(NULL, BUSY_CHANNEL).live, 0);
}

static void t_a_written_post_counts_after_the_time_it_was_written_for(ctest_t *test) {
    const busy_row planned = {.post_state = EDITORIAL_POST_SCHEDULED_STATE};
    const busy_row live = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE};
    const busy_row *const rows[] = {&planned, &live};
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        busy_open(test, rows[index]);
        posting_approval_mark_no_event(busy_state.posts[0].event_id);
        posting_event_times_tick(&busy_state.times, (int64_t)(BUSY_START + 3600) * 1000000);
        busy_expect(test, index == 0 ? 1u : 0u, 0, index == 0 ? 0u : 1u);
    }
}

static void t_a_lost_answer_counts_without_a_due_time(ctest_t *test) {
    const busy_row lost = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_UNKNOWN_STATE};
    busy_open(test, &lost);
    busy_state.pubs[0].due_utc = 0;
    busy_expect(test, 0, 1, 0);
}

static void t_the_first_of_two_posts_is_named(ctest_t *test) {
    const busy_row live = {.post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_LIVE_STATE};
    busy_open(test, &live);
    busy_state.posts[1] = busy_state.posts[0];
    busy_state.posts[1].post_id[0] = 10;
    busy_state.pubs[1] = busy_state.pubs[0];
    busy_state.pubs[1].pub_id[0] = 6;
    busy_state.pubs[1].post_id[0] = 10;
    busy_expect(test, 0, 0, 2);
}

CTEST_SUITE("posting_content_busy",
            {"the_first_of_two_posts_is_named", t_the_first_of_two_posts_is_named},
            {"a_written_post_counts_after_the_time_it_was_written_for", t_a_written_post_counts_after_the_time_it_was_written_for},
            {"a_lost_answer_counts_without_a_due_time", t_a_lost_answer_counts_without_a_due_time},
            {"every_state_of_a_post_before_its_event", t_every_state_of_a_post_before_its_event},
            {"after_the_event_only_what_is_under_way_counts", t_after_the_event_only_what_is_under_way_counts},
            {"the_start_of_the_event_now_decides", t_the_start_of_the_event_now_decides},
            {"two_revisions_online_are_one_message", t_two_revisions_online_are_one_message},
            {"a_written_post_is_live_until_it_is_taken_down", t_a_written_post_is_live_until_it_is_taken_down})
