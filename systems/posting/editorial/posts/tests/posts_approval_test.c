#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"

static posts_draft_req draft_one;
static posts_draft_req draft_two;
static posts_draft_req draft_three;
static posts_draft_req draft_four;
static editorial_post_drafted out_draft;
static editorial_post_approved out_app;
static editorial_post_scheduled out_sch;
static editorial_rejected out_rej;

static void t_approve_records_person_and_content_hash(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t expected[EDITORIAL_HASH_BYTES];
    posts_approve_req req;
    const posts_entry *entry;
    test_reset();
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Evening gathering");
    CHECK(test, test_fold_draft(&draft_one, 1000, 1));
    CHECK(test, test_draft_hash(&draft_one, expected));
    req = test_approve_req(1, 1, 77, 0);
    CHECK(test, posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_APPROVED, &out_app, sizeof out_app, 2));
    test_make_id(post_id, 0xA0, 1);
    entry = posts_find(&test_state, post_id);
    CHECK(test, entry != NULL);
    CHECK_EQ_U64(test, entry->state, 3);
    CHECK_EQ_U64(test, entry->approver, 77);
    CHECK_EQ_MEM(test, entry->approved_hash, 32, expected, 32);
}

static void t_approve_refuses_person_zero(ctest_t *test) {
    posts_approve_req req;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    req = test_approve_req(1, 1, 0, 0);
    CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
}

static void t_approve_refuses_mismatched_hash(ctest_t *test) {
    posts_approve_req req;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    req = test_approve_req(1, 1, 5, 0);
    req.fact.content_hash[0] = (uint8_t)(req.fact.content_hash[0] ^ 0xFFu);
    CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
}

static void t_approve_refuses_cut_field(ctest_t *test) {
    posts_approve_req req;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    req = test_approve_req(1, 1, 5, 0x0004);
    CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 5);
}

static void t_edit_after_stale_requires_fresh_approval(ctest_t *test) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t zero_hash[EDITORIAL_HASH_BYTES] = {0};
    posts_stale_req stale = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, 1);
    posts_approve_req old_app;
    posts_approve_req new_app;
    const posts_entry *entry;
    test_reset();
    CHECK(test, test_seed_state(1, 3, 1000, 1));
    old_app = test_approve_req(1, 1, 7, 0);
    draft_one = test_draft_req(1, 2, POSTS_ACTOR_PERSON, "Updated announcement");
    CHECK(test, test_fold_fixed(EDITORIAL_POST_STALE, &stale.fact, sizeof stale.fact, 3));
    CHECK(test, test_fold_draft(&draft_one, 2000, 4));
    test_make_id(post_id, 0xA0, 1);
    entry = posts_find(&test_state, post_id);
    CHECK_EQ_U64(test, entry->approver, 0);
    CHECK_EQ_MEM(test, entry->approved_hash, 32, zero_hash, 32);
    old_app.fact.revision = 2;
    CHECK(test, !posts_approve(&test_state, &old_app, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
    new_app = test_approve_req(1, 2, 19, 0);
    CHECK(test, posts_approve(&test_state, &new_app, &out_app, &out_rej));
}

static void t_content_hash_changes_with_text_image_and_lang(ctest_t *test) {
    uint8_t base_hash[32], text_hash[32], img_hash[32], lang_hash[32];
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Hello");
    draft_two = draft_one;
    draft_three = draft_one;
    draft_four = draft_one;
    draft_two.text = "Hello!";
    draft_two.fact.text_bytes = 6;
    test_set_image(draft_three.fact.images, 0, "portrait");
    draft_four.fact.lang[0] = 'b';
    draft_four.fact.lang[1] = 'g';
    CHECK(test, test_draft_hash(&draft_one, base_hash));
    CHECK(test, test_draft_hash(&draft_two, text_hash));
    CHECK(test, test_draft_hash(&draft_three, img_hash));
    CHECK(test, test_draft_hash(&draft_four, lang_hash));
    CHECK(test, memcmp(base_hash, text_hash, 32) != 0);
    CHECK(test, memcmp(base_hash, img_hash, 32) != 0);
    CHECK(test, memcmp(base_hash, lang_hash, 32) != 0);
}

static void t_schedule_refuses_channel_mismatch_or_bad_revision(ctest_t *test) {
    posts_schedule_req bad_chan = test_schedule_req(1, 1, POSTS_ACTOR_PERSON, 1800009000);
    posts_schedule_req bad_rev = test_schedule_req(1, 2, POSTS_ACTOR_PERSON, 1800009000);
    test_reset();
    CHECK(test, test_seed_state(1, 3, 1000, 1));
    bad_chan.fact.channel = 2;
    CHECK(test, !posts_schedule(&test_state, &bad_chan, &out_sch, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
    CHECK(test, !posts_schedule(&test_state, &bad_rev, &out_sch, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 6);
}

static void t_fold_rejects_corrupt_approval_hash_and_person_zero(ctest_t *test) {
    posts_approve_req bad_hash;
    posts_approve_req zero_person;
    uint8_t post_id[16];
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    bad_hash = test_approve_req(1, 1, 5, 0);
    bad_hash.fact.content_hash[3] = (uint8_t)(bad_hash.fact.content_hash[3] ^ 1u);
    zero_person = test_approve_req(1, 1, 0, 0);
    CHECK(test, !test_fold_fixed(EDITORIAL_POST_APPROVED, &bad_hash.fact, sizeof bad_hash.fact, 2));
    CHECK(test, !test_fold_fixed(EDITORIAL_POST_APPROVED, &zero_person.fact, sizeof zero_person.fact, 3));
    test_make_id(post_id, 0xA0, 1);
    CHECK_EQ_U64(test, posts_find(&test_state, post_id)->state, 1);
    CHECK_EQ_U64(test, test_state.unapplied, 2);
}

static void t_edit_refuses_mismatched_identity_or_revision(ctest_t *test) {
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    draft_one = test_draft_req(1, 2, POSTS_ACTOR_PERSON, "Changed");
    draft_one.fact.channel = 2;
    CHECK(test, !posts_edit(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
    draft_one = test_draft_req(1, 3, POSTS_ACTOR_PERSON, "Skipped");
    CHECK(test, !posts_edit(&test_state, &draft_one, &out_draft, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
    draft_one = test_draft_req(1, 2, POSTS_ACTOR_PERSON, "Valid");
    CHECK(test, posts_edit(&test_state, &draft_one, &out_draft, &out_rej));
}

CTEST_SUITE("posts_approval",
            {"approve_records_person_and_content_hash", t_approve_records_person_and_content_hash},
            {"approve_refuses_person_zero", t_approve_refuses_person_zero},
            {"approve_refuses_mismatched_hash", t_approve_refuses_mismatched_hash},
            {"approve_refuses_cut_field", t_approve_refuses_cut_field},
            {"edit_after_stale_requires_fresh_approval", t_edit_after_stale_requires_fresh_approval},
            {"content_hash_changes_with_text_image_and_lang", t_content_hash_changes_with_text_image_and_lang},
            {"schedule_refuses_channel_mismatch_or_bad_revision", t_schedule_refuses_channel_mismatch_or_bad_revision},
            {"fold_rejects_corrupt_approval_hash_and_person_zero",
             t_fold_rejects_corrupt_approval_hash_and_person_zero},
            {"edit_refuses_mismatched_identity_or_revision", t_edit_refuses_mismatched_identity_or_revision})
