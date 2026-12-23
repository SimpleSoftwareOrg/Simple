#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

enum { CLOSED_OLD = 0x88, CLOSED_NEW = 0x99 };

static void seed_published_draft(const calendar_event_set *event, uint8_t post_id[16]) {
    drafting_bench_route route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                  .enabled = 1, .lang = "en"};
    drafting_bench_enable_channel(1, 1, "one");
    drafting_bench_set_route(&route);
    drafting_bench_put_event(event);
    drafting_bench_fold_emitted_drafts();
    drafting_post_id(event->event_id, 1, "en", post_id);
    drafting_bench_forget();
}

static void seed_live_pub(const uint8_t post_id[16], uint8_t tag) {
    editorial_pub_due due;
    editorial_pub_live live;
    memset(&due, 0, sizeof due);
    memset(due.pub_id, tag, 16);
    memcpy(due.post_id, post_id, 16);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    drafting_bench_fold(EDITORIAL_PUB_DUE, &due, sizeof due, true);
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, due.pub_id, 16);
    live.channel = 1;
    live.actor = 1;
    drafting_bench_fold(EDITORIAL_PUB_LIVE, &live, sizeof live, true);
}

static bool closed_is_live(uint8_t tag) {
    const drafting_state *state = drafting_bench_state();
    for (uint32_t index = 0; index < DRAFTING_PUBS_CAP; index++) {
        const drafting_pub *pub = &state->pubs[index];
        if (pub->used != 0 && pub->pub_id[0] == tag) return pub->state == EDITORIAL_PUB_LIVE_STATE;
    }
    return false;
}

static void closed_seed(ctest_t *test, calendar_event_set *event, uint8_t post_id[16]) {
    *event = (calendar_event_set){.start_utc = DRAFTING_BENCH_START_UTC + 86400,
                                  .end_utc = DRAFTING_BENCH_START_UTC + 96400, .brand = 1, .status = 1};
    drafting_bench_event_id(event->event_id, 12);
    CHECK(test, drafting_bench_open());
    seed_published_draft(event, post_id);
    CHECK_EQ_I64(test, drafting_bench_set_route_story(1u, 1u, 1u), EVTEST_OK);
    seed_live_pub(post_id, CLOSED_OLD);
}

static void closed_down(ctest_t *test, const uint8_t post_id[16], uint8_t reason) {
    editorial_pub_follow_closed closed = {.channel = 1, .reason = reason};
    memset(closed.pub_id, CLOSED_OLD, 16);
    memcpy(closed.post_id, post_id, 16);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed, true), EVTEST_OK);
}

static void closed_change(ctest_t *test, const calendar_event_set *event) {
    drafting_bench_content content = {.description_en = "Live story changed"};
    drafting_bench_forget();
    CHECK_EQ_I64(test, drafting_bench_put_content(event->event_id, &content), EVTEST_OK);
}

static void t_a_deleted_message_is_not_called_online(ctest_t *test) {
    calendar_event_set event;
    uint8_t post_id[16];
    closed_seed(test, &event, post_id);
    closed_down(test, post_id, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    closed_change(test, &event);
    for (uint32_t nth = 0; nth < drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED); nth++) {
        editorial_pub_attention attention;
        memcpy(&attention, drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, nth, NULL), sizeof attention);
        CHECK(test, attention.pub_id[0] != CLOSED_OLD);
    }
}

static void t_only_the_new_message_is_named_after_a_replacement(ctest_t *test) {
    calendar_event_set event;
    editorial_pub_attention attention;
    uint8_t post_id[16];
    closed_seed(test, &event, post_id);
    seed_live_pub(post_id, CLOSED_NEW);
    closed_down(test, post_id, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    closed_change(test, &event);
    CHECK_EQ_U64(test, drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    if (drafting_bench_count(EDITORIAL_PUB_ATTENTION_NEEDED) != 1) return;
    memcpy(&attention, drafting_bench_record(EDITORIAL_PUB_ATTENTION_NEEDED, 0, NULL), sizeof attention);
    CHECK_EQ_U64(test, attention.pub_id[0], CLOSED_NEW);
}

static void t_a_closed_message_is_forgotten_after_a_replay(ctest_t *test) {
    calendar_event_set event;
    uint8_t post_id[16];
    closed_seed(test, &event, post_id);
    editorial_pub_attention attention = {.revision = 1, .channel = 1, .reason = EDITORIAL_ATTENTION_EVENT_CHANGED};
    memset(attention.pub_id, CLOSED_OLD, 16);
    memcpy(attention.post_id, post_id, 16);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true), EVTEST_OK);
    CHECK_EQ_U64(test, drafting_attention_count(drafting_bench_state()), 1);
    closed_down(test, post_id, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, drafting_bench_refold());
    CHECK_EQ_U64(test, drafting_attention_count(drafting_bench_state()), 0);
    CHECK(test, !closed_is_live(CLOSED_OLD));
}

static void t_a_text_that_fits_stays_online_and_is_asked_anew(ctest_t *test) {
    calendar_event_set event;
    uint8_t post_id[16];
    editorial_pub_attention attention = {.revision = 1, .channel = 1, .reason = EDITORIAL_ATTENTION_EVENT_CHANGED};
    closed_seed(test, &event, post_id);
    memset(attention.pub_id, CLOSED_OLD, 16);
    memcpy(attention.post_id, post_id, 16);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true), EVTEST_OK);
    CHECK(test, drafting_text_is_asked(drafting_bench_state(), attention.pub_id));
    closed_down(test, post_id, EDITORIAL_FOLLOW_CLOSED_UNUSED);
    CHECK(test, closed_is_live(CLOSED_OLD) && drafting_text_is_asked(drafting_bench_state(), attention.pub_id));
    closed_down(test, post_id, EDITORIAL_FOLLOW_CLOSED_TEXT_FITS);
    CHECK(test, closed_is_live(CLOSED_OLD) && !drafting_text_is_asked(drafting_bench_state(), attention.pub_id));
    CHECK(test, drafting_text_is_settled(drafting_bench_state(), post_id, 1u) && !drafting_text_is_settled(drafting_bench_state(), post_id, 2u));
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention, true), EVTEST_OK);
    CHECK(test, !drafting_text_is_settled(drafting_bench_state(), post_id, 1u));
}

static void t_a_bad_closing_is_not_applied(ctest_t *test) {
    calendar_event_set event;
    editorial_pub_follow_closed closed = {.channel = 1, .reason = EDITORIAL_FOLLOW_CLOSED_MAX + 1};
    uint8_t post_id[16];
    closed_seed(test, &event, post_id);
    memset(closed.pub_id, CLOSED_OLD, 16);
    memcpy(closed.post_id, post_id, 16);
    CHECK_EQ_I64(test, drafting_bench_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed, true), EVTEST_OK);
    CHECK(test, closed_is_live(CLOSED_OLD));
}

CTEST_SUITE("drafting_closed",
            {"a_deleted_message_is_not_called_online", t_a_deleted_message_is_not_called_online},
            {"only_the_new_message_is_named_after_a_replacement", t_only_the_new_message_is_named_after_a_replacement},
            {"a_closed_message_is_forgotten_after_a_replay", t_a_closed_message_is_forgotten_after_a_replay},
            {"a_text_that_fits_stays_online_and_is_asked_anew", t_a_text_that_fits_stays_online_and_is_asked_anew},
            {"a_bad_closing_is_not_applied", t_a_bad_closing_is_not_applied})
