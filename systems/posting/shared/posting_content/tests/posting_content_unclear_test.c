#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"

enum { CUNCLEAR_START = 1800007200, CUNCLEAR_DUE = 1800003600, CUNCLEAR_CHANNEL = 3 };

static posting_content_state cunclear_state;
static uint8_t cunclear_mode = EDITORIAL_MODE_API;
static const uint8_t cunclear_post[EDITORIAL_ID_BYTES] = {9};
static const uint8_t cunclear_pub[EDITORIAL_ID_BYTES] = {5};

static void cunclear_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&cunclear_state, &head, payload);
    }
}

static void cunclear_open(ctest_t *test, int64_t due_utc) {
    editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = CUNCLEAR_START, .revision = 1,
                                   .text_bytes = 4, .channel = CUNCLEAR_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    editorial_pub_due due = {.pub_id = {5}, .post_id = {9}, .due_utc = due_utc, .revision = 1, .channel = CUNCLEAR_CHANNEL,
                             .mode = cunclear_mode};
    memset(&cunclear_state, 0, sizeof cunclear_state);
    CHECK(test, posting_content_kit_event(&cunclear_state, fact.event_id, CUNCLEAR_START));
    CHECK(test, posting_content_kit_post(&cunclear_state, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&cunclear_state, cunclear_post));
    cunclear_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void cunclear_wait(uint8_t reason) {
    editorial_pub_waits_person event = {.pub_id = {5}, .reason = reason};
    cunclear_fold(EDITORIAL_PUB_WAITS_PERSON, &event, sizeof event);
}

static uint8_t cunclear_why(ctest_t *test, uint32_t revision) {
    static posting_content_approval found;
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        posting_content_post *post = &cunclear_state.posts[index];
        if (memcmp(post->post_id, cunclear_post, EDITORIAL_ID_BYTES) == 0) post->revision = revision;
    }
    CHECK(test, posting_content_approval_of(&cunclear_state, cunclear_post, &found));
    return found.send_why;
}

static void t_cunclear_another_revision_waits_for_the_answer(ctest_t *test) {
    const uint8_t *found;
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_wait(EDITORIAL_WAIT_UNKNOWN);
    CHECK_EQ_U64(test, cunclear_why(test, 1u), POSTING_APPROVAL_OK);
    CHECK_EQ_U64(test, cunclear_why(test, 2u), POSTING_APPROVAL_UNCLEAR);
    found = posting_content_unclear_pub(&cunclear_state, cunclear_post, 2u);
    CHECK(test, found != NULL && memcmp(found, cunclear_pub, EDITORIAL_ID_BYTES) == 0);
    CHECK(test, posting_content_unclear_pub(&cunclear_state, cunclear_pub, 2u) == NULL);
    CHECK(test, posting_content_unclear_pub(NULL, cunclear_post, 2u) == NULL);
}

static void cunclear_live(uint8_t pub_num, uint8_t actor, const char *number) {
    static _Alignas(8) unsigned char bytes[sizeof(editorial_pub_live) + 8];
    editorial_pub_live live = {.pub_id = {pub_num}, .channel = CUNCLEAR_CHANNEL, .actor = actor, .confirmed = 1, .remote_id_bytes = 2};
    memcpy(bytes, &live, sizeof live);
    memcpy(bytes + sizeof live, number, 2u);
    cunclear_fold(EDITORIAL_PUB_LIVE, bytes, sizeof live + 2u);
}

static void t_cunclear_a_possible_match_waits_for_a_word(ctest_t *test) {
    editorial_pub_follow_closed closed = {.pub_id = {5}, .reason = EDITORIAL_FOLLOW_CLOSED_NOT_THIS};
    cunclear_open(test, CUNCLEAR_DUE);
    CHECK(test, !posting_content_is_planned_by_hand(&cunclear_state, cunclear_post));
    cunclear_live(5, EDITORIAL_PUB_ACTOR_SYSTEM, "42");
    CHECK(test, posting_content_open_match(&cunclear_state, cunclear_post) != NULL);
    CHECK(test, posting_content_is_planned_by_hand(&cunclear_state, cunclear_post));
    CHECK(test, !posting_content_is_planned_by_hand(&cunclear_state, cunclear_pub));
    CHECK(test, !posting_content_is_planned_by_hand(&cunclear_state, NULL) && !posting_content_is_planned_by_hand(NULL, cunclear_post));
    cunclear_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed);
    CHECK(test, posting_content_open_match(&cunclear_state, cunclear_post) == NULL);
    CHECK(test, posting_content_is_planned_by_hand(&cunclear_state, cunclear_post));
}

static void t_cunclear_only_a_lost_send_counts(ctest_t *test) {
    editorial_pub_failed failed = {.pub_id = {5}, .channel = CUNCLEAR_CHANNEL};
    for (uint8_t reason = 0; reason <= EDITORIAL_WAIT_UNKNOWN + 2; reason++) {
        cunclear_open(test, CUNCLEAR_DUE);
        cunclear_wait(reason);
        CHECK_EQ_U64(test, cunclear_why(test, 2u), reason == EDITORIAL_WAIT_UNKNOWN ? POSTING_APPROVAL_UNCLEAR : POSTING_APPROVAL_OK);
    }
    cunclear_open(test, 0);
    cunclear_wait(EDITORIAL_WAIT_UNKNOWN);
    CHECK_EQ_U64(test, cunclear_why(test, 2u), POSTING_APPROVAL_OK);
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_wait(EDITORIAL_WAIT_UNKNOWN);
    cunclear_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
    CHECK_EQ_U64(test, cunclear_why(test, 2u), POSTING_APPROVAL_OK);
}

static bool cunclear_may_go(uint8_t number) {
    static posting_content_view view;
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {number};
    return posting_content_lookup(&cunclear_state, pub_id, &view) && view.approved != 0;
}

static void cunclear_next(ctest_t *test, int64_t due_utc) {
    editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = CUNCLEAR_START, .revision = 2,
                                   .text_bytes = 4, .channel = CUNCLEAR_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    editorial_pub_due due = {.pub_id = {6}, .post_id = {9}, .due_utc = CUNCLEAR_DUE, .revision = 2, .channel = CUNCLEAR_CHANNEL,
                             .mode = cunclear_mode};
    editorial_pub_in_flight flight = {.pub_id = {5}, .channel = CUNCLEAR_CHANNEL};
    cunclear_open(test, due_utc);
    cunclear_fold(EDITORIAL_PUB_IN_FLIGHT, &flight, sizeof flight);
    CHECK(test, cunclear_may_go(5));
    CHECK(test, posting_content_kit_post(&cunclear_state, &fact, "Next"));
    CHECK(test, posting_content_kit_approve(&cunclear_state, cunclear_post));
    cunclear_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void t_cunclear_a_worker_may_hold_the_last_text_already(ctest_t *test) {
    editorial_pub_waits_person event = {.pub_id = {5}, .reason = 0};
    cunclear_mode = EDITORIAL_MODE_DESK;
    cunclear_next(test, CUNCLEAR_DUE);
    CHECK(test, !cunclear_may_go(6));
    cunclear_fold(EDITORIAL_PUB_WAITS_PERSON, &event, sizeof event);
    CHECK(test, cunclear_may_go(6));
    cunclear_next(test, 0);
    CHECK(test, cunclear_may_go(6));
    cunclear_mode = EDITORIAL_MODE_API;
}

static void t_cunclear_a_new_text_waits_for_the_word_on_a_match(ctest_t *test) {
    editorial_post_drafted fact = {.post_id = {9}, .event_id = {7}, .event_start_utc = CUNCLEAR_START, .revision = 2,
                                   .text_bytes = 4, .channel = CUNCLEAR_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    editorial_pub_follow_closed closed = {.pub_id = {5}, .reason = EDITORIAL_FOLLOW_CLOSED_NOT_THIS};
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_live(5, EDITORIAL_PUB_ACTOR_SYSTEM, "42");
    CHECK(test, posting_content_kit_post(&cunclear_state, &fact, "Next"));
    CHECK(test, posting_content_kit_approve(&cunclear_state, cunclear_post));
    CHECK_EQ_U64(test, cunclear_why(test, 2u), POSTING_APPROVAL_UNCLEAR);
    cunclear_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed);
    CHECK_EQ_U64(test, cunclear_why(test, 2u), POSTING_APPROVAL_OK);
    CHECK(test, posting_content_is_planned_by_hand(&cunclear_state, cunclear_post));
}

static void cunclear_ended(uint8_t result) {
    channels_ended ended = {.pub_id = {5}, .channel = CUNCLEAR_CHANNEL, .operation = CHANNELS_OP_SEND, .result = result};
    cunclear_fold(CHANNELS_ENDED, &ended, sizeof ended);
}

static void t_cunclear_an_answer_counts_before_it_is_told(ctest_t *test) {
    static const uint8_t results[2] = {CHANNELS_RESULT_LIVE, CHANNELS_RESULT_UNKNOWN};
    for (uint32_t index = 0; index < 2; index++) {
        cunclear_next(test, CUNCLEAR_DUE);
        cunclear_ended(results[index]);
        CHECK(test, !cunclear_may_go(6));
        CHECK_EQ_U64(test, cunclear_why(test, 2u), POSTING_APPROVAL_OK);
        CHECK(test, posting_content_unclear_pub(&cunclear_state, cunclear_post, 2u) == NULL);
        cunclear_next(test, 0);
        cunclear_ended(results[index]);
        CHECK(test, cunclear_may_go(6));
    }
}

static void t_cunclear_a_send_that_waits_for_its_next_try_does_not_count(ctest_t *test) {
    cunclear_next(test, CUNCLEAR_DUE);
    CHECK(test, cunclear_may_go(6));
    cunclear_ended(CHANNELS_RESULT_RETRY);
    CHECK(test, cunclear_may_go(6));
    cunclear_ended(CHANNELS_RESULT_UNKNOWN);
    CHECK(test, !cunclear_may_go(6));
    cunclear_ended(CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK(test, cunclear_may_go(6));
}

static void cunclear_tick(int64_t now_utc) {
    const ev_selector *selector = &posting_content_module.selectors[0];
    static _Alignas(8) unsigned char tick[64];
    ev_head head = {.len = sizeof tick, .kind = EDITORIAL_CLOCK_TICK, .seq = 2, .time_us = now_utc * 1000000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == head.kind) selector->folds[index].fold(&cunclear_state, &head, tick);
    }
}

static void cunclear_due(void) {
    editorial_pub_due due = {.pub_id = {5}, .post_id = {9}, .due_utc = CUNCLEAR_DUE, .revision = 1, .channel = CUNCLEAR_CHANNEL,
                             .mode = 1};
    cunclear_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void t_cunclear_a_second_sending_ends_with_the_start(ctest_t *test) {
    editorial_pub_failed failed = {.pub_id = {5}, .channel = CUNCLEAR_CHANNEL, .retryable = 1};
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_wait(EDITORIAL_WAIT_UNKNOWN);
    cunclear_due();
    cunclear_tick(CUNCLEAR_START);
    CHECK(test, cunclear_may_go(5));
    cunclear_tick(INT64_C(4000000000));
    CHECK(test, cunclear_may_go(5));
    cunclear_tick(CUNCLEAR_START + 1);
    CHECK(test, !cunclear_may_go(5));
    CHECK_EQ_U64(test, cunclear_why(test, 1u), POSTING_APPROVAL_EVENT_BEGUN);
    cunclear_fold(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
    cunclear_due();
    CHECK(test, !cunclear_may_go(5));
}

static void t_cunclear_a_sending_planned_before_the_start_ends_with_it(ctest_t *test) {
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_tick(CUNCLEAR_START);
    CHECK(test, cunclear_may_go(5));
    cunclear_tick(CUNCLEAR_START + 1);
    CHECK(test, !cunclear_may_go(5));
    CHECK_EQ_U64(test, cunclear_why(test, 1u), POSTING_APPROVAL_OK);
}

static void t_cunclear_a_time_after_the_start_is_kept(ctest_t *test) {
    cunclear_open(test, CUNCLEAR_START + 1);
    cunclear_tick(CUNCLEAR_START + 2);
    CHECK(test, cunclear_may_go(5));
}

static void t_cunclear_a_live_post_is_not_held_for_the_start(ctest_t *test) {
    static posting_content_view view;
    uint8_t pub_id[EDITORIAL_ID_BYTES] = {5};
    editorial_pub_live live = {.pub_id = {5}, .channel = CUNCLEAR_CHANNEL};
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
    cunclear_tick(CUNCLEAR_START + 1);
    CHECK(test, posting_content_lookup(&cunclear_state, pub_id, &view));
    CHECK_EQ_U64(test, view.starts_past, 0u);
    CHECK(test, view.approved != 0);
}

static void cunclear_without_event(ctest_t *test) {
    editorial_post_drafted fact = {.post_id = {9}, .event_start_utc = CUNCLEAR_START, .revision = 1, .text_bytes = 4,
                                   .channel = CUNCLEAR_CHANNEL, .brand = 1, .lang = {'e', 'n'}};
    posting_approval_mark_no_event(fact.event_id);
    CHECK(test, posting_content_kit_post(&cunclear_state, &fact, "Text"));
    CHECK(test, posting_content_kit_approve(&cunclear_state, cunclear_post));
}

static void t_cunclear_a_post_without_an_event_may_go_after_its_own_time(ctest_t *test) {
    cunclear_open(test, CUNCLEAR_DUE);
    cunclear_without_event(test);
    cunclear_wait(EDITORIAL_WAIT_UNKNOWN);
    cunclear_due();
    cunclear_tick(CUNCLEAR_START);
    CHECK(test, cunclear_may_go(5));
    cunclear_tick(CUNCLEAR_START + 1);
    CHECK_EQ_U64(test, cunclear_why(test, 1u), POSTING_APPROVAL_OK);
    CHECK(test, cunclear_may_go(5));
}

CTEST_SUITE("posting_content_unclear",
            {"another_revision_waits_for_the_answer", t_cunclear_another_revision_waits_for_the_answer},
            {"a_possible_match_waits_for_a_word", t_cunclear_a_possible_match_waits_for_a_word},
            {"a_new_text_waits_for_the_word_on_a_match", t_cunclear_a_new_text_waits_for_the_word_on_a_match},
            {"only_a_lost_send_counts", t_cunclear_only_a_lost_send_counts},
            {"an_answer_counts_before_it_is_told", t_cunclear_an_answer_counts_before_it_is_told},
            {"a_send_that_waits_for_its_next_try_does_not_count", t_cunclear_a_send_that_waits_for_its_next_try_does_not_count},
            {"a_second_sending_ends_with_the_start", t_cunclear_a_second_sending_ends_with_the_start},
            {"a_worker_may_hold_the_last_text_already", t_cunclear_a_worker_may_hold_the_last_text_already},
            {"a_post_without_an_event_may_go_after_its_own_time", t_cunclear_a_post_without_an_event_may_go_after_its_own_time},
            {"a_sending_planned_before_the_start_ends_with_it",
             t_cunclear_a_sending_planned_before_the_start_ends_with_it},
            {"a_time_after_the_start_is_kept", t_cunclear_a_time_after_the_start_is_kept},
            {"a_live_post_is_not_held_for_the_start", t_cunclear_a_live_post_is_not_held_for_the_start})
