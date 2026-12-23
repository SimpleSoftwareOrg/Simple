#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum { ROOM_POSTS = 2048, ROOM_PLANNED = 3, ROOM_TEXT_BYTES = 7 };

static posting_content_state room_state;
static posting_content_state room_other;
static unsigned char room_draft[sizeof(editorial_post_drafted) + ROOM_TEXT_BYTES];

static void room_fold(uint16_t kind, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    const ev_selector *selector = &posting_content_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&room_state, &head, payload);
    }
}

static void room_id(uint8_t out[EDITORIAL_ID_BYTES], uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = 0xA1u;
    memcpy(out + 12, &number, sizeof number);
}

static void room_write(uint32_t number, uint32_t revision) {
    editorial_post_drafted draft = {.revision = revision, .text_bytes = ROOM_TEXT_BYTES, .channel = 1, .brand = 1,
                                    .lang = {'e', 'n'}, .origin = 1};
    room_id(draft.post_id, number);
    memcpy(room_draft, &draft, sizeof draft);
    memcpy(room_draft + sizeof draft, "Evening", ROOM_TEXT_BYTES);
    room_fold(EDITORIAL_POST_DRAFTED, room_draft, sizeof room_draft);
}

static void room_approve(uint32_t number, uint32_t revision) {
    editorial_post_approved approved = {.revision = revision, .person = 9};
    room_id(approved.post_id, number);
    room_fold(EDITORIAL_POST_APPROVED, &approved, sizeof approved);
}

static void room_plan(uint32_t number, uint32_t revision) {
    editorial_post_scheduled scheduled = {.revision = revision, .channel = 1};
    room_id(scheduled.post_id, number);
    room_fold(EDITORIAL_POST_SCHEDULED, &scheduled, sizeof scheduled);
}

static void room_reject(uint32_t number) {
    editorial_post_rejected rejected = {.revision = 1, .person = 9};
    room_id(rejected.post_id, number);
    room_fold(EDITORIAL_POST_REJECTED, &rejected, sizeof rejected);
}

static void room_send(uint32_t number) {
    editorial_pub_due due = {.due_utc = 1800000000, .revision = 1, .channel = 1, .mode = 1};
    editorial_pub_live live = {.channel = 1, .actor = 1};
    room_id(due.post_id, number);
    room_id(due.pub_id, number);
    room_id(live.pub_id, number);
    room_fold(EDITORIAL_PUB_DUE, &due, sizeof due);
    room_fold(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static const posting_content_post *room_find(uint32_t number) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    room_id(post_id, number);
    for (uint32_t index = 0; index < POSTING_CONTENT_POSTS_CAP; index++) {
        const posting_content_post *post = &room_state.posts[index];
        if (post->used != 0 && memcmp(post->post_id, post_id, sizeof post_id) == 0) return post;
    }
    return NULL;
}

static uint32_t room_held(uint32_t first, uint32_t count, uint8_t state) {
    uint32_t held = 0;
    for (uint32_t number = first; number < first + count; number++) {
        const posting_content_post *post = room_find(number);
        if (post != NULL && post->state == state) held++;
    }
    return held;
}

static void room_fill(uint8_t last_state) {
    memset(&room_state, 0, sizeof room_state);
    for (uint32_t number = 1; number <= ROOM_POSTS; number++) {
        room_write(number, 1);
        if (last_state >= EDITORIAL_POST_APPROVED_STATE) room_approve(number, 1);
        if (last_state >= EDITORIAL_POST_SCHEDULED_STATE) room_plan(number, 1);
    }
}

static void t_room_unsent_posts_all_stay_and_one_more_gets_none(ctest_t *test) {
    static const uint8_t states[] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    for (uint32_t index = 0; index < sizeof states; index++) {
        room_fill(states[index]);
        CHECK_EQ_U64(test, room_held(1, ROOM_POSTS, states[index]), ROOM_POSTS);
        CHECK_EQ_U64(test, room_state.posts_dropped, 0);
        room_write(ROOM_POSTS + 1u, 1);
        CHECK(test, room_find(ROOM_POSTS + 1u) == NULL);
        CHECK_EQ_U64(test, room_held(1, ROOM_POSTS, states[index]), ROOM_POSTS);
        CHECK_EQ_U64(test, room_state.posts_dropped, 1);
    }
}

static void t_room_a_rejected_post_keeps_its_row_too(ctest_t *test) {
    room_fill(EDITORIAL_POST_DRAFT);
    for (uint32_t number = 1; number <= ROOM_PLANNED; number++) room_reject(number);
    room_write(ROOM_POSTS + 1u, 1);
    CHECK(test, room_find(ROOM_POSTS + 1u) == NULL);
    CHECK_EQ_U64(test, room_held(1, ROOM_PLANNED, EDITORIAL_POST_REJECTED_STATE), ROOM_PLANNED);
}

static void t_room_the_new_text_of_a_live_post_knows_it_is_online(ctest_t *test) {
    const posting_content_post *post;
    memset(&room_state, 0, sizeof room_state);
    room_write(1, 1);
    room_approve(1, 1);
    room_plan(1, 1);
    room_send(1);
    for (uint32_t number = 2; number <= ROOM_POSTS + 1u; number++) room_write(number, 1);
    room_write(1, 2);
    post = room_find(1);
    CHECK(test, post != NULL);
    if (post == NULL) return;
    CHECK_EQ_U64(test, post->revision, 2);
    CHECK_EQ_U64(test, post->older_live, 1);
}

static void t_room_a_post_without_its_row_never_starts_anew(ctest_t *test) {
    memset(&room_state, 0, sizeof room_state);
    room_write(7, 2);
    CHECK(test, room_find(7) == NULL);
    CHECK_EQ_U64(test, room_state.posts_dropped, 1);
    room_approve(7, 2);
    room_plan(7, 2);
    CHECK(test, room_find(7) == NULL);
    room_write(8, 1);
    room_write(8, 2);
    CHECK(test, room_find(8) != NULL);
}

static void t_room_a_start_from_the_log_finds_the_same_rows(ctest_t *test) {
    room_fill(EDITORIAL_POST_SCHEDULED_STATE);
    room_write(ROOM_POSTS + 1u, 1);
    room_write(ROOM_PLANNED, 2);
    room_other = room_state;
    room_fill(EDITORIAL_POST_SCHEDULED_STATE);
    room_write(ROOM_POSTS + 1u, 1);
    room_write(ROOM_PLANNED, 2);
    CHECK_EQ_I64(test, memcmp(&room_state, &room_other, sizeof room_state), 0);
    CHECK_EQ_U64(test, room_held(1, ROOM_POSTS, EDITORIAL_POST_SCHEDULED_STATE), ROOM_POSTS - 1u);
    CHECK_EQ_U64(test, room_held(ROOM_PLANNED, 1, EDITORIAL_POST_DRAFT), 1);
}

CTEST_SUITE("posting_content_room",
            {"unsent_posts_all_stay_and_one_more_gets_none", t_room_unsent_posts_all_stay_and_one_more_gets_none},
            {"a_rejected_post_keeps_its_row_too", t_room_a_rejected_post_keeps_its_row_too},
            {"the_new_text_of_a_live_post_knows_it_is_online", t_room_the_new_text_of_a_live_post_knows_it_is_online},
            {"a_post_without_its_row_never_starts_anew", t_room_a_post_without_its_row_never_starts_anew},
            {"a_start_from_the_log_finds_the_same_rows", t_room_a_start_from_the_log_finds_the_same_rows})
