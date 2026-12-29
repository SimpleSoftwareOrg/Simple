#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"
#include "systems/posting/foreign/posting_foreign.h"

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
    uint8_t expected_v3[EDITORIAL_HASH_BYTES];
    posts_approve_req req;
    const posts_entry *entry;
    test_reset();
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Evening gathering");
    CHECK(test, test_fold_draft(&draft_one, 1000, 1));
    CHECK(test, test_draft_hash(&draft_one, expected));
    CHECK(test, test_approval_hash(expected, expected_v3));
    req = test_approve_req(1, 1, 77, 0);
    CHECK(test, posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_APPROVED, &out_app, sizeof out_app, 2));
    test_make_id(post_id, 0xA0, 1);
    entry = posts_find(&test_state, post_id);
    CHECK(test, entry != NULL);
    CHECK_EQ_U64(test, entry->state, 3);
    CHECK_EQ_U64(test, entry->approver, 77);
    CHECK_EQ_MEM(test, entry->approved_hash, 32, expected_v3, 32);
}

static void check_yes(ctest_t *test, uint32_t person, int64_t moment_us) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    test_make_id(post_id, 0xA0, 1);
    entry = posts_find(&test_state, post_id);
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_U64(test, entry->yes_person, person);
    CHECK_EQ_I64(test, entry->yes_us, moment_us);
}

static void t_the_yes_keeps_its_person_and_moment_until_a_new_text(ctest_t *test) {
    posts_stale_req stale = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, 1);
    posts_approve_req req;
    int64_t moment_us;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    check_yes(test, 0u, 0);
    req = test_approve_req(1, 1, 77, 0);
    CHECK(test, posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_APPROVED, &out_app, sizeof out_app, 2));
    test_make_id(post_id, 0xA0, 1);
    moment_us = posts_find(&test_state, post_id)->updated_us;
    CHECK(test, moment_us != 0);
    check_yes(test, 77u, moment_us);
    CHECK(test, test_fold_fixed(EDITORIAL_POST_STALE, &stale.fact, sizeof stale.fact, 3));
    CHECK_EQ_U64(test, posts_find(&test_state, post_id)->approver, 0u);
    check_yes(test, 77u, moment_us);
    draft_one = test_draft_req(1, 2, POSTS_ACTOR_PERSON, "Updated announcement");
    CHECK(test, test_fold_draft(&draft_one, 2000, 4));
    check_yes(test, 0u, 0);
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
    static posts_approve_req old_app;
    static posts_approve_req new_app;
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

static bool approve_again(uint32_t revision) {
    posts_approve_req req = test_approve_req(1, 1, 7, 0);
    req.fact.revision = revision;
    req.again = 1;
    return posts_approve(&test_state, &req, &out_app, &out_rej);
}

static void t_approving_again_is_for_the_next_revision_of_a_stale_post(ctest_t *test) {
    posts_stale_req stale = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, 1);
    test_reset();
    CHECK(test, test_seed_state(1, 3, 1000, 1));
    CHECK(test, !approve_again(1) && !approve_again(2));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_STALE, &stale.fact, sizeof stale.fact, 3));
    CHECK(test, !approve_again(0) && !approve_again(1) && !approve_again(3));
    CHECK(test, approve_again(2));
    CHECK_EQ_U64(test, out_app.revision, 2);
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

static unsigned char appr_img_raw[sizeof(calendar_event_images_set) + sizeof(calendar_image_row)];
static calendar_image_row appr_img_row;
static posts_approve_req appr_req_room;
static posts_schedule_req appr_sch_room;

static bool fold_event_image(uint32_t event_num, const char *variant, const char *url, uint64_t seq) {
    calendar_event_images_set head;
    ev_head evh = {.len = sizeof appr_img_raw, .kind = POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET,
                   .seq = seq, .time_us = 1000 + (int64_t)seq};
    memset(&head, 0, sizeof head);
    memset(&appr_img_row, 0, sizeof appr_img_row);
    test_make_id(head.event_id, 0xE0, event_num);
    head.count = 1u;
    appr_img_row.order = 1u;
    appr_img_row.var_len = (uint8_t)strlen(variant);
    appr_img_row.url_len = (uint16_t)strlen(url);
    memcpy(appr_img_row.variant, variant, appr_img_row.var_len);
    memcpy(appr_img_row.url, url, appr_img_row.url_len);
    memcpy(appr_img_raw, &head, sizeof head);
    memcpy(appr_img_raw + sizeof head, &appr_img_row, sizeof appr_img_row);
    return posts_fold(&test_state, &evh, appr_img_raw);
}

static bool compute_v1_hash(const posts_draft_req *request, uint8_t out[EDITORIAL_HASH_BYTES]) {
    uint8_t text_dig[SHA256_BYTES];
    uint8_t img_dig[SHA256_BYTES];
    uint8_t joined[69];
    uint8_t raw_len[2];
    if (!sha256_of(request->text, request->fact.text_bytes, text_dig)) return false;
    if (!sha256_of(request->fact.images, (size_t)request->fact.image_count * 32u, img_dig)) return false;
    raw_len[0] = (uint8_t)(request->fact.text_bytes & 0xFFu);
    raw_len[1] = (uint8_t)((request->fact.text_bytes >> 8) & 0xFFu);
    memcpy(joined, text_dig, 32u);
    memcpy(joined + 32u, img_dig, 32u);
    joined[64] = request->fact.image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    joined[67] = (uint8_t)request->fact.lang[0];
    joined[68] = (uint8_t)request->fact.lang[1];
    return sha256_of(joined, sizeof joined, out);
}

static void t_image_url_change_invalidates_approval_and_blocks_schedule(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t first_hash[32];
    uint8_t second_hash[32];
    test_reset();
    test_make_id(post_id, 0xA0, 1);
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Photo show");
    CHECK(test, fold_event_image(1, "square", "https://media.club.example/e/old.jpg", 1));
    CHECK(test, test_fold_draft(&draft_one, 1000, 2));
    CHECK(test, posts_post_content_hash(&test_state, post_id, first_hash));
    appr_req_room = test_approve_req(1, 1, 7, 0);
    CHECK(test, posts_approve(&test_state, &appr_req_room, &out_app, &out_rej));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_APPROVED, &out_app, sizeof out_app, 3));
    CHECK(test, fold_event_image(1, "square", "https://media.club.example/e/new.jpg", 4));
    CHECK(test, posts_post_content_hash(&test_state, post_id, second_hash));
    CHECK(test, memcmp(first_hash, second_hash, 32) != 0);
    appr_sch_room = test_schedule_req(1, 1, POSTS_ACTOR_PERSON, 1800009000);
    CHECK(test, !posts_schedule(&test_state, &appr_sch_room, &out_sch, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 7);
}

static void approve_with_shown_hash(ctest_t *test, const uint8_t post_id[16]) {
    uint8_t shown[32];
    CHECK(test, posts_post_content_hash(&test_state, post_id, shown));
    CHECK(test, test_approval_hash(shown, appr_req_room.fact.content_hash));
    CHECK(test, posts_approve(&test_state, &appr_req_room, &out_app, &out_rej));
}

static void t_post_content_hash_matches_approve_check(ctest_t *test) {
    uint8_t post_id[16];
    test_reset();
    test_make_id(post_id, 0xA0, 1);
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Show and approve");
    CHECK(test, fold_event_image(1, "square", "https://media.club.example/e/one.jpg", 1));
    CHECK(test, test_fold_draft(&draft_one, 1000, 2));
    memset(&appr_req_room, 0, sizeof appr_req_room);
    memcpy(appr_req_room.fact.post_id, post_id, 16);
    appr_req_room.fact.revision = 1u;
    appr_req_room.fact.person = 9u;
    appr_req_room.actor = POSTS_ACTOR_PERSON;
    approve_with_shown_hash(test, post_id);
    CHECK(test, fold_event_image(1, "square", "https://media.club.example/e/two.jpg", 3));
    CHECK(test, !posts_approve(&test_state, &appr_req_room, &out_app, &out_rej));
    approve_with_shown_hash(test, post_id);
}

static void t_legacy_v1_approval_log_folds_until_next_draft(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t v1_hash[32];
    posts_stale_req stale = test_stale_req(1, 1, POSTS_ACTOR_SYSTEM, 1);
    test_reset();
    test_make_id(post_id, 0xA0, 1);
    draft_one = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Legacy post");
    CHECK(test, fold_event_image(1, "square", "https://media.club.example/e/old.jpg", 1));
    CHECK(test, test_fold_draft(&draft_one, 1000, 2));
    CHECK(test, compute_v1_hash(&draft_one, v1_hash));
    memset(&appr_req_room, 0, sizeof appr_req_room);
    memcpy(appr_req_room.fact.post_id, post_id, 16);
    appr_req_room.fact.revision = 1u;
    appr_req_room.fact.person = 7u;
    appr_req_room.actor = POSTS_ACTOR_PERSON;
    memcpy(appr_req_room.fact.content_hash, v1_hash, 32);
    CHECK(test, !posts_approve(&test_state, &appr_req_room, &out_app, &out_rej));
    CHECK(test, test_fold_fixed(EDITORIAL_POST_APPROVED, &appr_req_room.fact, sizeof appr_req_room.fact, 3));
    CHECK_EQ_U64(test, posts_find(&test_state, post_id)->state, 3);
    CHECK_EQ_U64(test, posts_find(&test_state, post_id)->hash_version, 1);
    CHECK(test, test_fold_fixed(EDITORIAL_POST_STALE, &stale.fact, sizeof stale.fact, 4));
    draft_two = test_draft_req(1, 2, POSTS_ACTOR_SYSTEM, "Legacy post");
    CHECK(test, test_fold_draft(&draft_two, 2000, 5));
    CHECK_EQ_U64(test, posts_find(&test_state, post_id)->hash_version, 2);
}

static void t_cut_refuses_each_used_field_and_allows_each_unused_field(ctest_t *test) {
    posts_approve_req req;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    for (uint16_t bit = 0; bit < 9u; bit++) {
        uint16_t cut = (uint16_t)(1u << bit);
        uint16_t other = (uint16_t)(0x01FFu & (uint16_t)~cut);
        req = test_approve_req(1, 1, 5, cut);
        req.used_fields = cut;
        req.has_used_fields = 1u;
        CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
        CHECK_EQ_U64(test, out_rej.reason, 5);
        req.used_fields = other;
        CHECK(test, posts_approve(&test_state, &req, &out_app, &out_rej));
    }
    req = test_approve_req(1, 1, 5, 0x0002u);
    req.used_fields = 0u;
    req.has_used_fields = 1u;
    CHECK(test, posts_approve(&test_state, &req, &out_app, &out_rej));
    req = test_approve_req(1, 1, 5, 0x0200u);
    req.used_fields = 0u;
    req.has_used_fields = 1u;
    CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 5);
}

static void t_approve_records_no_used_fields_fails_closed(ctest_t *test) {
    posts_approve_req req;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    req = test_approve_req(1, 1, 5, 0x0002u);
    CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 5);
    req = test_approve_req(1, 1, 5, 0x0200u);
    req.has_used_fields = 1u;
    CHECK(test, !posts_approve(&test_state, &req, &out_app, &out_rej));
    CHECK_EQ_U64(test, out_rej.reason, 5);
}

CTEST_SUITE("posts_approval",
            {"the_yes_keeps_its_person_and_moment_until_a_new_text", t_the_yes_keeps_its_person_and_moment_until_a_new_text},
            {"approve_records_person_and_content_hash", t_approve_records_person_and_content_hash},
            {"approve_refuses_person_zero", t_approve_refuses_person_zero},
            {"approve_refuses_mismatched_hash", t_approve_refuses_mismatched_hash},
            {"approve_refuses_cut_field", t_approve_refuses_cut_field},
            {"edit_after_stale_requires_fresh_approval", t_edit_after_stale_requires_fresh_approval},
            {"approving_again_is_for_the_next_revision_of_a_stale_post", t_approving_again_is_for_the_next_revision_of_a_stale_post},
            {"content_hash_changes_with_text_image_and_lang", t_content_hash_changes_with_text_image_and_lang},
            {"schedule_refuses_channel_mismatch_or_bad_revision", t_schedule_refuses_channel_mismatch_or_bad_revision},
            {"fold_rejects_corrupt_approval_hash_and_person_zero",
             t_fold_rejects_corrupt_approval_hash_and_person_zero},
            {"edit_refuses_mismatched_identity_or_revision", t_edit_refuses_mismatched_identity_or_revision},
            {"image_url_change_invalidates_approval_and_blocks_schedule",
             t_image_url_change_invalidates_approval_and_blocks_schedule},
            {"post_content_hash_matches_approve_check", t_post_content_hash_matches_approve_check},
            {"legacy_v1_approval_log_folds_until_next_draft", t_legacy_v1_approval_log_folds_until_next_draft},
            {"cut_refuses_each_used_field_and_allows_each_unused_field",
             t_cut_refuses_each_used_field_and_allows_each_unused_field},
            {"approve_records_no_used_fields_fails_closed",
             t_approve_records_no_used_fields_fails_closed})
