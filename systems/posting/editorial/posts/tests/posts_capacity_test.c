#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"

static char long_text[8193];
static char long_note[513];
static posts_draft_req draft_one;
static posts_draft_req draft_two;
static posts_draft_req draft_three;
static editorial_post_drafted out_draft;
static editorial_rejected out_rej;

static void t_limits_and_sizes_match_spec(ctest_t *test) {
    CHECK_EQ_U64(test, POSTS_CAP, 2048);
    CHECK_EQ_U64(test, POSTS_EVENTS_CAP, 128);
    CHECK_EQ_U64(test, EDITORIAL_TEXT_MAX, 8192);
    CHECK_EQ_U64(test, EDITORIAL_NOTE_MAX, 512);
    CHECK_EQ_U64(test, EDITORIAL_IMAGES_MAX, 4);
    CHECK_EQ_U64(test, EDITORIAL_CHANNELS_MAX, 16);
    CHECK_EQ_U64(test, sizeof(posts_entry), 368);
    CHECK_EQ_U64(test, sizeof(posts_event_images), 4768);
    CHECK_EQ_U64(test, offsetof(posts_event_images, reserved), 26);
    CHECK_EQ_U64(test, offsetof(posts_event_images, event_end_s), 28);
    CHECK_EQ_U64(test, offsetof(posts_event_images, images), 32);
    CHECK_EQ_U64(test, sizeof(posts_state), 19415112);
    CHECK_EQ_U64(test, posts_module.state_bytes, 19415112);
}

static void t_posts_full_refuses_next_with_no_partial_state(ctest_t *test) {
    uint8_t overflow_id[16];
    test_reset();
    for (uint32_t num = 1; num <= 2048; num++) {
        draft_one = test_draft_req(num, 1, POSTS_ACTOR_SYSTEM, "Item");
        CHECK(test, test_fold_draft(&draft_one, 1000 + (int64_t)num, num));
    }
    CHECK_EQ_U64(test, test_state.count, 2048);
    draft_one = test_draft_req(2049, 1, POSTS_ACTOR_SYSTEM, "Too many");
    CHECK(test, !posts_create(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 1);
    CHECK(test, !test_fold_draft(&draft_one, 5000, 2049));
    test_make_id(overflow_id, 0xA0, 2049);
    CHECK(test, posts_find(&test_state, overflow_id) == NULL);
    CHECK_EQ_U64(test, test_state.count, 2048);
}

static void t_text_length_at_limit_passes_and_past_limit_refuses(ctest_t *test) {
    memset(long_text, 'a', sizeof long_text);
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "");
    draft_two = test_draft_req(2, 1, POSTS_ACTOR_SYSTEM, "");
    draft_one.text = long_text;
    draft_one.fact.text_bytes = 8192;
    draft_two.text = long_text;
    draft_two.fact.text_bytes = 8193;
    test_reset();
    CHECK(test, posts_create(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK(test, !posts_create(&test_state, &draft_two, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 3);
    CHECK_EQ_U64(test, test_state.count, 0);
}

static void t_note_length_at_limit_passes_and_past_limit_refuses(ctest_t *test) {
    posts_reject_req ok_req = test_reject_req(1, 1, POSTS_ACTOR_PERSON, "");
    posts_reject_req bad_req = test_reject_req(1, 1, POSTS_ACTOR_PERSON, "");
    editorial_post_rejected fact;
    memset(long_note, 'b', sizeof long_note);
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    ok_req.note = long_note;
    ok_req.fact.note_bytes = 512;
    bad_req.note = long_note;
    bad_req.fact.note_bytes = 513;
    CHECK(test, posts_reject(&test_state, &ok_req, &fact, &out_rej));
    CHECK(test, !posts_reject(&test_state, &bad_req, &fact, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 3);
}

static void t_image_count_at_limit_passes_and_past_limit_refuses(ctest_t *test) {
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Imgs");
    draft_two = test_draft_req(2, 1, POSTS_ACTOR_SYSTEM, "Imgs");
    draft_one.fact.image_count = 4;
    test_set_image(draft_one.fact.images, 0, "square");
    test_set_image(draft_one.fact.images, 1, "portrait");
    test_set_image(draft_one.fact.images, 2, "landscape-text");
    test_set_image(draft_one.fact.images, 3, "banner-2");
    draft_two.fact.image_count = 5;
    test_reset();
    CHECK(test, posts_create(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK(test, !posts_create(&test_state, &draft_two, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 4);
}

static void t_channel_bounds_and_bad_channel_reason(ctest_t *test) {
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Ch");
    draft_two = test_draft_req(2, 1, POSTS_ACTOR_SYSTEM, "Ch");
    draft_three = test_draft_req(3, 1, POSTS_ACTOR_SYSTEM, "Ch");
    draft_one.fact.channel = 0;
    draft_two.fact.channel = 16;
    draft_three.fact.channel = 17;
    test_reset();
    CHECK(test, !posts_create(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 2);
    CHECK(test, posts_create(&test_state, &draft_two, &out_draft, &out_rej));
    CHECK(test, !posts_create(&test_state, &draft_three, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 2);
}

static void t_bad_image_name_lang_and_reserved_refused(ctest_t *test) {
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Text");
    draft_two = test_draft_req(2, 1, POSTS_ACTOR_SYSTEM, "Text");
    draft_three = test_draft_req(3, 1, POSTS_ACTOR_SYSTEM, "Text");
    test_set_image(draft_one.fact.images, 0, "BAD_IMG");
    draft_two.fact.lang[0] = 'E';
    draft_three.fact.reserved[3] = 1;
    test_reset();
    CHECK(test, !posts_create(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
    CHECK(test, !posts_create(&test_state, &draft_two, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
    CHECK(test, !posts_create(&test_state, &draft_three, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
}

CTEST_SUITE("posts_capacity",
            {"limits_and_sizes_match_spec", t_limits_and_sizes_match_spec},
            {"posts_full_refuses_next_with_no_partial_state", t_posts_full_refuses_next_with_no_partial_state},
            {"text_length_at_limit_passes_and_past_limit_refuses",
             t_text_length_at_limit_passes_and_past_limit_refuses},
            {"note_length_at_limit_passes_and_past_limit_refuses",
             t_note_length_at_limit_passes_and_past_limit_refuses},
            {"image_count_at_limit_passes_and_past_limit_refuses",
             t_image_count_at_limit_passes_and_past_limit_refuses},
            {"channel_bounds_and_bad_channel_reason", t_channel_bounds_and_bad_channel_reason},
            {"bad_image_name_lang_and_reserved_refused", t_bad_image_name_lang_and_reserved_refused})
