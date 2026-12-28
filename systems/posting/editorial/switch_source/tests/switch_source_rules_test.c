#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_source/switch_source.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

static uint32_t switch_source_rules_pub_place(uint32_t slot) {
    return (uint32_t)POSTING_CONTENT_POSTS_CAP + slot;
}

static void switch_source_rules_test_empty_and_bad_places(ctest_t *test) {
    switch_list_item item;
    const switch_source_facts empty = {0};
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, &item));
    CHECK(test, !switch_source_kit_call(1u, 0, SWITCH_SOURCE_PLACES - 1u, &item));
    CHECK(test, !switch_source_kit_call(1u, 0, SWITCH_SOURCE_PLACES, &item));
    CHECK(test, !switch_source_kit_call(1u, 0, 0u, NULL));
    CHECK(test, !switch_source_kit_call(0u, 0, 0u, &item));
    CHECK(test, !switch_source_kit_call(17u, 0, 0u, &item));
    CHECK(test, !switch_source_read(&empty, 0u, &item));
}

static void switch_source_rules_test_empty_state_is_empty(ctest_t *test) {
    switch_list_item item;
    switch_source_kit_clear();
    for (uint32_t place = 0; place < SWITCH_SOURCE_PLACES; place++) {
        CHECK(test, !switch_source_kit_call(1u, 0, place, &item));
    }
}

static void switch_source_rules_test_pub_deletion_runs(ctest_t *test) {
    switch_list_item item;
    posting_content_post *post;
    posting_content_pub *pub;
    switch_source_kit_clear();
    switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
    post = switch_source_kit_post(1u, 1u);
    pub = switch_source_kit_pub(2u, post);
    pub->state = POSTING_BOOK_PUB_LIVE;
    pub->deletion = POSTING_BOOK_DELETION_RUNS;
    CHECK(test, switch_source_kit_call(1u, 0, switch_source_rules_pub_place(0u), &item));
    CHECK_EQ_U64(test, item.kind, SWITCH_LIST_DELETION);
    CHECK_EQ_I64(test, item.due_utc, 0);
    CHECK_EQ_U64(test, item.waits, SWITCH_LIST_WAITS_NOTHING);
    CHECK(test, memcmp(item.post_id, post->post_id, POSTING_BOOK_ID_BYTES) == 0);
    CHECK(test, memcmp(item.pub_id, pub->pub_id, POSTING_BOOK_ID_BYTES) == 0);
}

static void switch_source_rules_test_person_deletions_are_not_listed(ctest_t *test) {
    static const uint8_t STATES[4] = {POSTING_BOOK_DELETION_LOST, POSTING_BOOK_DELETION_REFUSED,
                                      POSTING_BOOK_DELETION_NOT_POSSIBLE, POSTING_BOOK_DELETION_KEPT};
    for (uint32_t index = 0; index < 4u; index++) {
        switch_list_item item;
        posting_content_post *post;
        posting_content_pub *pub;
        switch_source_kit_clear();
        switch_source_kit_channel(1u, POSTING_BOOK_MODE_API, 0u);
        post = switch_source_kit_post(1u, 1u);
        pub = switch_source_kit_pub(2u, post);
        pub->state = POSTING_BOOK_PUB_LIVE;
        pub->deletion = STATES[index];
        CHECK(test, !switch_source_kit_call(1u, 0, switch_source_rules_pub_place(0u), &item));
    }
}

CTEST_SUITE("switch_source_rules",
    {"empty_and_bad_places", switch_source_rules_test_empty_and_bad_places},
    {"empty_state_is_empty", switch_source_rules_test_empty_state_is_empty},
    {"pub_deletion_runs", switch_source_rules_test_pub_deletion_runs},
    {"person_deletions_are_not_listed", switch_source_rules_test_person_deletions_are_not_listed})
