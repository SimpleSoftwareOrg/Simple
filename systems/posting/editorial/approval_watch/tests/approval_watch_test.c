#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_watch/approval_watch.h"

enum { WATCH_START = 1800007200, WATCH_NOW = 1800000000 };

static posting_content_state watch_state;

static void watch_id(uint8_t out[16], uint8_t number) {
    memset(out, 0x40, 16);
    out[15] = number;
}

static void watch_rule(uint8_t enabled) {
    watch_state.places.routes[0] = (posting_route_row){.route_id = 1, .channel = 1, .kind_mask = 15, .enabled = enabled,
                                                       .lang = {'e', 'n'}, .used = 1};
}

static posting_content_post *watch_post(uint8_t number) {
    posting_content_post *post = &watch_state.posts[number];
    posting_content_approval found;
    posting_content_event *event = &watch_state.events[number];
    watch_id(event->event_id, number);
    event->start_utc = WATCH_START;
    event->end_utc = WATCH_START + 7200;
    event->status = POSTING_CONTENT_STATUS_PUBLISHED;
    event->has_core = 1;
    event->used = 1;
    watch_id(post->post_id, number);
    memcpy(post->event_id, event->event_id, 16);
    post->event_start_utc = WATCH_START;
    post->revision = 4;
    post->channel = 1;
    memcpy(post->lang, "en", 2);
    post->used = 1;
    watch_rule(1);
    post->state = EDITORIAL_POST_APPROVED_STATE;
    if (!posting_content_approval_of(&watch_state, post->post_id, &found)) return NULL;
    memcpy(post->approved_hash, found.hash, sizeof post->approved_hash);
    memcpy(post->approved_around, found.around, sizeof post->approved_around);
    post->approved_button = found.current;
    post->approval_form = 1;
    post->button_known = 1;
    post->has_approval = 1;
    return post;
}

static bool watch_find(approval_watch_finding *found) {
    approval_watch_walk walk = {.now_utc = WATCH_NOW};
    return approval_watch_next(&watch_state, &walk, found);
}

static void t_a_holding_approval_is_no_finding(ctest_t *test) {
    approval_watch_finding found;
    uint8_t other[16];
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, !approval_watch_has_approved(&watch_state, NULL));
    CHECK(test, watch_post(3) != NULL);
    watch_id(other, 9);
    CHECK(test, approval_watch_has_approved(&watch_state, NULL));
    CHECK(test, approval_watch_has_approved(&watch_state, watch_state.posts[3].event_id));
    CHECK(test, !approval_watch_has_approved(&watch_state, other));
    CHECK(test, !watch_find(&found));
}

static void t_each_cause_has_its_reasons(ctest_t *test) {
    posting_event_fact removed = {.event_id = watch_state.events[3].event_id, .source_seq = 9, .time_us = 9, .kind = POSTING_EVENT_REMOVED};
    approval_watch_finding found;
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, watch_post(3) != NULL);
    watch_state.events[3].start_utc += 60;
    CHECK(test, watch_find(&found));
    CHECK_EQ_U64(test, found.why, 7);
    CHECK_EQ_U64(test, found.stale_reason, 1);
    CHECK_EQ_U64(test, found.live_reason, 1);
    CHECK_EQ_U64(test, found.revision, 4);
    watch_state.events[3].start_utc -= 60;
    watch_state.events[3].status = POSTING_CONTENT_STATUS_CANCELLED;
    CHECK(test, watch_find(&found));
    CHECK_EQ_U64(test, found.stale_reason, 3);
    CHECK_EQ_U64(test, found.live_reason, 0);
    watch_state.events[3].has_core = 0;
    CHECK(test, watch_find(&found));
    CHECK_EQ_U64(test, found.why, 18);
    CHECK_EQ_U64(test, found.stale_reason, 1);
    CHECK_EQ_U64(test, found.live_reason, 0);
    CHECK(test, posting_event_times_take(&watch_state.times, &removed));
    CHECK(test, watch_find(&found));
    CHECK_EQ_U64(test, found.why, 3);
    CHECK_EQ_U64(test, found.stale_reason, 2);
    watch_state.posts[3].approval_form = 0;
    CHECK(test, watch_find(&found));
    CHECK_EQ_U64(test, found.stale_reason, 4);
}

static void t_a_changed_address_asks_for_a_look_at_a_live_post(ctest_t *test) {
    approval_watch_finding found;
    posting_content_route_ids *ids = &watch_state.places.channel_route_ids[0];
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, watch_post(3) != NULL);
    ids->present = 1;
    ids->count = 1;
    ids->items[0].kind = EDITORIAL_ROUTE_ID_OTHER;
    ids->items[0].len = 25;
    memcpy(ids->items[0].value, "https://www.example.test/", 25);
    watch_state.events[3].slug_len = 4;
    memcpy(watch_state.events[3].slug, "show", 4);
    CHECK(test, watch_find(&found));
    CHECK_EQ_U64(test, found.why, 8);
    CHECK_EQ_U64(test, found.stale_reason, 1);
    CHECK_EQ_U64(test, found.live_reason, 5);
}

static void t_past_events_are_left_alone(ctest_t *test) {
    approval_watch_finding found;
    approval_watch_walk late = {.now_utc = WATCH_START + 61};
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, watch_post(3) != NULL);
    watch_state.events[3].status = POSTING_CONTENT_STATUS_COMPLETED;
    CHECK(test, !approval_watch_next(&watch_state, &late, &found));
    late = (approval_watch_walk){.now_utc = WATCH_START + 61};
    watch_state.events[3].status = POSTING_CONTENT_STATUS_PUBLISHED;
    watch_state.events[3].start_utc += 60;
    CHECK(test, !approval_watch_next(&watch_state, &late, &found));
}

static void t_an_event_taken_from_the_calendar_page_stops_a_new_post(ctest_t *test) {
    static const uint8_t statuses[2] = {4, POSTING_CONTENT_STATUS_COMPLETED};
    approval_watch_finding found;
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, watch_post(3) != NULL);
    for (uint32_t index = 0; index < 2u; index++) {
        watch_state.events[3].status = statuses[index];
        CHECK(test, watch_find(&found));
        CHECK_EQ_U64(test, found.stale_reason, EDITORIAL_STALE_EVENT_WITHHELD);
    }
    watch_state.posts[3].approval_form = 2;
    CHECK(test, !watch_find(&found) || found.stale_reason != EDITORIAL_STALE_EVENT_WITHHELD);
}

static void t_a_walk_visits_every_post_once(ctest_t *test) {
    approval_watch_walk walk = {.now_utc = WATCH_NOW};
    approval_watch_finding found;
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, watch_post(2) != NULL && watch_post(9) != NULL && watch_post(11) != NULL);
    watch_state.events[2].start_utc += 60;
    watch_state.events[11].start_utc += 60;
    CHECK(test, approval_watch_next(&watch_state, &walk, &found));
    CHECK_EQ_U64(test, found.post_id[15], 2);
    CHECK(test, approval_watch_next(&watch_state, &walk, &found));
    CHECK_EQ_U64(test, found.post_id[15], 11);
    CHECK(test, !approval_watch_next(&watch_state, &walk, &found));
    CHECK(test, !approval_watch_next(NULL, &walk, &found));
}

static void t_an_approval_for_an_edit_is_judged_as_an_edit(ctest_t *test) {
    approval_watch_finding found;
    memset(&watch_state, 0, sizeof watch_state);
    CHECK(test, watch_post(3) != NULL);
    watch_state.posts[3].approval_form = 2;
    watch_state.events[3].status = POSTING_CONTENT_STATUS_CANCELLED;
    CHECK(test, !watch_find(&found));
    watch_state.events[3].start_utc += 60;
    CHECK(test, watch_find(&found));
}

CTEST_SUITE("approval_watch",
            {"a_holding_approval_is_no_finding", t_a_holding_approval_is_no_finding},
            {"each_cause_has_its_reasons", t_each_cause_has_its_reasons},
            {"a_changed_address_asks_for_a_look_at_a_live_post", t_a_changed_address_asks_for_a_look_at_a_live_post},
            {"past_events_are_left_alone", t_past_events_are_left_alone},
            {"an_event_taken_from_the_calendar_page_stops_a_new_post", t_an_event_taken_from_the_calendar_page_stops_a_new_post},
            {"a_walk_visits_every_post_once", t_a_walk_visits_every_post_once},
            {"an_approval_for_an_edit_is_judged_as_an_edit", t_an_approval_for_an_edit_is_judged_as_an_edit})
