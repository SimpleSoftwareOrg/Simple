#include <string.h>

#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "ctest/ctest.h"

static const char posts_role_words[] = "You may not read the posts yet.";
static const char *const posts_blocks[] = {"posts_waiting", "posts_planned", "posts_not_sent"};

static face_day_kit *posts_kit(const char *block, uint8_t role) {
    face_day_kit *kit = face_day_kit_begin(block);
    if (!face_posts_stage_begin(role)) return NULL;
    kit->has_posts = true;
    kit->ask.now_utc = POSTING_VIEW_WAIT_KIT_NOW;
    kit->asking.now_s = POSTING_VIEW_WAIT_KIT_NOW;
    kit->person = (may_person){.person = POSTS_STAGE_OWNER, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    return kit;
}

static bool posts_three_lists(uint8_t role) {
    face_day_kit *kit = posts_kit(posts_blocks[2], role);
    if (kit == NULL) return false;
    face_day_kit_block(kit, posts_blocks[0]);
    face_day_kit_block(kit, posts_blocks[1]);
    return face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static bool posts_shown_one(uint8_t role, const char *thing) {
    face_day_kit *kit = posts_kit("post", role);
    if (kit == NULL) return false;
    kit->thing = thing == NULL ? face_posts_stage_hex(0) : thing;
    return face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_every_block_of_the_table_binds(ctest_t *test) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        CHECK(test, drawn != NULL && face_day_kit_drawn(drawn->name) == drawn);
        CHECK(test, face_day_kit_bound(face_day_kit_begin(drawn->name)));
    }
    CHECK(test, face_block_at(FACE_BLOCKS_ALL) == NULL && face_block_at(UINT32_MAX) == NULL);
}

static uint32_t posts_say_of(const char *const *words, uint32_t count) {
    uint32_t said = 0;
    for (uint32_t index = 0; index < count; index++) said += face_day_kit_says(words[index]) ? 1 : 0;
    return said;
}

static uint32_t posts_numbers_said(void) {
    uint32_t said = 0;
    for (uint32_t place = 0; place < 4; place++) said += face_day_kit_says(face_posts_stage_hex(place)) ? 1 : 0;
    return said;
}

static void t_the_lists_hold_their_posts(ctest_t *test) {
    static const char *const never[] = {posts_role_words, "could not be read", "No post waits.", "No post is planned."};
    CHECK(test, posts_three_lists(POSTING_ROLE_READER));
    CHECK(test, !face_day_kit_says("approve it") && !face_day_kit_says("Nothing now") && !face_day_kit_says("Waits for a yes"));
    CHECK_EQ_U64(test, posts_numbers_said(), 4);
    CHECK_EQ_U64(test, posts_say_of(never, 4), 0);
}

static bool posts_not_sent_list_ready(void) {
    face_day_kit *kit = posts_kit(posts_blocks[2], POSTING_ROLE_EDITOR);
    return kit != NULL && face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_a_post_that_was_not_sent_says_why_and_what_to_do(ctest_t *test) {
    static const char *const says[] = {"Posts not sent", "A person reported that it was not posted", "after all."};
    static const char *const again[] = {"A person reported that it was not posted", "Not sent: "};
    CHECK(test, posts_not_sent_list_ready());
    CHECK(test, face_day_kit_says(says[0]) && face_day_kit_says("Not sent"));
    CHECK(test, face_day_kit_says(face_posts_stage_hex(3)) && !face_day_kit_says(face_posts_stage_hex(4)));
    CHECK(test, posts_shown_one(POSTING_ROLE_EDITOR, face_posts_stage_hex(3)));
    CHECK_EQ_U64(test, posts_say_of(says, 3), 2);
    CHECK(test, face_day_kit_says("Not sent") && face_day_kit_says("Next step, through Claude"));
    CHECK_EQ_U64(test, posts_say_of(again, 2), 1);
}

static void t_an_owner_without_the_role_is_told_how(ctest_t *test) {
    static const char *const never[] = {"No post waits.", "No post is planned.", "No post is left unsent.", "This post is not here."};
    CHECK(test, posts_three_lists(POSTING_ROLE_NONE));
    CHECK_EQ_U64(test, face_day_kit_count(posts_role_words), 1);
    CHECK(test, face_day_kit_says("Give me the role of a reader in posting."));
    CHECK(test, face_day_kit_says("This list opens with the same role."));
    CHECK_EQ_U64(test, posts_say_of(never, 4), 0);
    CHECK_EQ_U64(test, posts_numbers_said(), 0);
    CHECK(test, posts_shown_one(POSTING_ROLE_NONE, NULL) && face_day_kit_says(posts_role_words));
    CHECK_EQ_U64(test, posts_say_of(never, 4), 0);
}

static void t_empty_lists_say_so(ctest_t *test) {
    face_day_kit *kit = posts_kit(posts_blocks[0], POSTING_ROLE_READER);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    face_day_kit_block(kit, posts_blocks[1]);
    memset(posting_view_bench_posts(), 0, sizeof(posts_state));
    memset(posting_view_bench_pubs(), 0, sizeof(publications_book));
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says("No post waits.") && face_day_kit_says("No post is planned."));
    face_day_kit_block(kit, posts_blocks[2]);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("Nothing now: Posts not sent."));
}

static void t_one_post_and_an_unknown_one(ctest_t *test) {
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, NULL));
    CHECK(test, face_day_kit_says("Post body") && face_day_kit_says("This page only shows.") && !face_day_kit_says("This post is not here."));
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, "ffffffffffffffffffffffffffffffff") && face_day_kit_says("This post is not here."));
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, "no") && face_day_kit_says("This post is not here."));
}

static void t_nobody_else_reads_a_post(ctest_t *test) {
    static const char *const blocks[] = {"posts_waiting", "posts_planned", "posts_not_sent", "post"};
    for (uint32_t index = 0; index < sizeof blocks / sizeof blocks[0]; index++) {
        face_day_kit *kit = posts_kit(blocks[index], POSTING_ROLE_EDITOR);
        CHECK(test, kit != NULL);
        if (kit == NULL) return;
        kit->person.flags = MAY_IS_ACTIVE;
        kit->thing = face_posts_stage_hex(0);
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, !face_day_kit_says(posts_role_words) && !face_day_kit_says("Post body"));
    }
}

CTEST_SUITE("face_posts_blocks", {"every_block_of_the_table_binds", t_every_block_of_the_table_binds},
            {"the_lists_hold_their_posts", t_the_lists_hold_their_posts},
            {"a_post_that_was_not_sent_says_why_and_what_to_do", t_a_post_that_was_not_sent_says_why_and_what_to_do},
            {"an_owner_without_the_role_is_told_how", t_an_owner_without_the_role_is_told_how},
            {"empty_lists_say_so", t_empty_lists_say_so}, {"one_post_and_an_unknown_one", t_one_post_and_an_unknown_one},
            {"nobody_else_reads_a_post", t_nobody_else_reads_a_post})
