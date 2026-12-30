#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_rows_kit.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_event_times/tests/posting_history_kit.h"

enum { POSTS_HISTORY_SEEDS = 30, POSTS_HISTORY_FACTS = 1500, POSTS_HISTORY_NOW_S = 1800000000 };

static bool posts_history_folds(uint16_t kind) {
    return kind == POSTING_FOREIGN_CALENDAR_EVENT_SET || kind == POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET ||
           kind == POSTING_FOREIGN_CALENDAR_EVENT_REMOVED;
}

static const posts_event_images *posts_history_find(const uint8_t event_id[16]) {
    for (uint32_t index = 0; index < POSTS_EVENTS_CAP; index++) {
        const posts_event_images *row = &test_state.events[index];
        if (row->used != 0 && memcmp(row->event_id, event_id, 16) == 0) return row;
    }
    return NULL;
}

static uint32_t posts_history_check(ctest_t *test, uint32_t event) {
    uint32_t core = history_kit_stamp(event, POSTING_EVENT_CORE);
    uint32_t images = history_kit_stamp(event, POSTING_EVENT_IMAGES);
    char text[HISTORY_KIT_STAMP_BYTES];
    uint8_t event_id[16];
    const posts_event_images *row;
    history_kit_id(event_id, event);
    row = posts_history_find(event_id);
    CHECK_EQ_U64(test, row != NULL, images != 0);
    if (row == NULL) return 0;
    CHECK_EQ_I64(test, row->event_end_s, core != 0 ? history_kit_start_utc(core) + 60 : 0);
    CHECK_EQ_U64(test, row->count, 1);
    history_kit_text(text, images);
    CHECK_EQ_MEM(test, row->images[0].url + 24, 8, text, 8);
    return 1;
}

static void posts_history_run(ctest_t *test, uint64_t seed) {
    test_reset();
    history_kit_start(seed);
    for (uint32_t count = 0; count < POSTS_HISTORY_FACTS; count++) {
        const history_kit_fact *fact = history_kit_next();
        if (posts_history_folds(fact->head.kind)) CHECK(test, posts_fold(&test_state, &fact->head, fact->payload));
    }
}

static void t_posts_history_random_facts_end_as_the_highest_number_model(ctest_t *test) {
    for (uint64_t seed = 1; seed <= POSTS_HISTORY_SEEDS; seed++) {
        uint32_t held = 0;
        uint32_t used = 0;
        posts_history_run(test, seed);
        for (uint32_t event = 0; event < HISTORY_KIT_EVENTS; event++) held += posts_history_check(test, event);
        for (uint32_t index = 0; index < POSTS_EVENTS_CAP; index++) used += test_state.events[index].used;
        CHECK_EQ_U64(test, used, held);
        CHECK_EQ_U64(test, test_state.unapplied, 0);
    }
}

static bool posts_history_remove(uint32_t number, uint64_t source_seq) {
    calendar_event_set event = posts_rows_event(number, 0);
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED, .len = 16, .seq = 1, .cause = source_seq};
    head.time_us = (int64_t)POSTS_HISTORY_NOW_S * 1000000;
    return posts_fold(&test_state, &head, event.event_id);
}

static bool posts_history_image(uint32_t number, uint64_t source_seq) {
    posts_rows_set_source(source_seq);
    return posts_rows_image_at(number, POSTS_HISTORY_NOW_S);
}

static void t_posts_history_ended_events_push_out_nothing_known(ctest_t *test) {
    test_reset();
    posts_rows_set_source(10000);
    for (uint32_t number = 1; number <= POSTS_EVENTS_CAP; number++) {
        CHECK(test, posts_rows_event_at(number, POSTS_HISTORY_NOW_S + 60, POSTS_HISTORY_NOW_S));
        CHECK(test, posts_rows_image_at(number, POSTS_HISTORY_NOW_S));
    }
    for (uint32_t number = 1000; number <= 1600; number++) {
        int64_t end_utc = POSTS_HISTORY_NOW_S - 1000000 + (int64_t)number;
        posts_rows_set_source(number);
        CHECK(test, posts_rows_event_at(number, end_utc, end_utc - 100));
        CHECK(test, posts_rows_image_at(number, end_utc - 100));
    }
    CHECK_EQ_U64(test, posts_rows_held(1, POSTS_EVENTS_CAP), POSTS_EVENTS_CAP);
    CHECK_EQ_U64(test, test_state.unapplied, 0);
}

static void t_posts_history_removal_forgets_what_is_older(ctest_t *test) {
    test_reset();
    CHECK(test, posts_history_image(1, 100));
    CHECK(test, posts_history_remove(1, 99));
    CHECK(test, posts_rows_find(1) != NULL);
    CHECK(test, posts_history_remove(1, 100));
    CHECK(test, posts_rows_find(1) == NULL);
    CHECK(test, posts_history_image(1, 99));
    CHECK(test, posts_rows_find(1) == NULL);
    CHECK(test, posts_history_image(1, 101));
    CHECK(test, posts_rows_find(1) != NULL);
}

static void t_posts_history_removal_updates_the_hash_of_its_posts(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t bare[32];
    uint8_t after[32];
    test_reset();
    CHECK(test, posts_rows_post(1, 1, POSTS_HISTORY_NOW_S + 60));
    test_make_id(post_id, 0xA0, 1);
    CHECK(test, posts_post_content_hash(&test_state, post_id, bare));
    CHECK(test, posts_history_image(1, 100));
    CHECK(test, posts_history_remove(1, 101));
    CHECK(test, posts_post_content_hash(&test_state, post_id, after));
    CHECK_EQ_MEM(test, after, 32, bare, 32);
    CHECK_EQ_MEM(test, posts_find(&test_state, post_id)->content_hash, 32, bare, 32);
}

CTEST_SUITE("posts_history",
            {"random_facts_end_as_the_highest_number_model", t_posts_history_random_facts_end_as_the_highest_number_model},
            {"ended_events_push_out_nothing_known", t_posts_history_ended_events_push_out_nothing_known},
            {"removal_forgets_what_is_older", t_posts_history_removal_forgets_what_is_older},
            {"removal_updates_the_hash_of_its_posts", t_posts_history_removal_updates_the_hash_of_its_posts})
