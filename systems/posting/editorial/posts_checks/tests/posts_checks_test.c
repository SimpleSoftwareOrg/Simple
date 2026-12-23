#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"

static void posts_checks_test_set_slot(char *images, uint8_t slot, const char *name) {
    size_t len = strlen(name);
    memcpy(images + (size_t)slot * 32u, name, len);
}

static void posts_checks_test_fill_draft(editorial_post_drafted *draft) {
    memset(draft, 0, sizeof *draft);
    draft->post_id[0] = 0x11;
    draft->event_id[0] = 0x22;
    draft->channel = 1;
    draft->brand = 1;
    draft->kind = 1;
    draft->image_count = 1;
    draft->lang[0] = 'e';
    draft->lang[1] = 'n';
    draft->origin = 1;
    memcpy(draft->images, "square", 6);
}

static void posts_checks_test_basic_ref(posts_content_ref *ref, char *images, const core_str_t *urls) {
    memset(ref, 0, sizeof *ref);
    ref->text = "Legacy";
    ref->text_bytes = 6u;
    ref->image_count = 1u;
    ref->images = images;
    ref->image_urls = urls;
    ref->lang[0] = 'e';
    ref->lang[1] = 'n';
}

static bool posts_checks_test_v1_expected(const posts_content_ref *ref, uint8_t out[32]) {
    uint8_t text_digest[32];
    uint8_t images_digest[32];
    uint8_t joined[69];
    uint8_t raw_len[2];
    uint16_t text_bytes = ref->text_bytes;
    if (!sha256_of(ref->text, ref->text_bytes, text_digest)) return false;
    if (!sha256_of(ref->images, (size_t)ref->image_count * 32u, images_digest)) return false;
    raw_len[0] = (uint8_t)(text_bytes & 0xFFu);
    raw_len[1] = (uint8_t)((text_bytes >> 8) & 0xFFu);
    memcpy(joined, text_digest, 32u);
    memcpy(joined + 32u, images_digest, 32u);
    joined[64] = ref->image_count;
    joined[65] = raw_len[0];
    joined[66] = raw_len[1];
    memcpy(joined + 67u, ref->lang, 2u);
    return sha256_of(joined, sizeof joined, out);
}

static void t_posts_checks_is_zero(ctest_t *test) {
    const uint8_t zeros[4] = {0u, 0u, 0u, 0u};
    const uint8_t one[4] = {0u, 0u, 1u, 0u};
    CHECK(test, posts_is_zero(zeros, 0u));
    CHECK(test, posts_is_zero(zeros, 4u));
    CHECK(test, !posts_is_zero(one, 4u));
}

static void t_posts_checks_valid_state(ctest_t *test) {
    CHECK(test, !posts_valid_state(0u));
    CHECK(test, posts_valid_state(1u));
    CHECK(test, posts_valid_state(2u));
    CHECK(test, posts_valid_state(3u));
    CHECK(test, posts_valid_state(4u));
    CHECK(test, posts_valid_state(5u));
    CHECK(test, posts_valid_state(6u));
    CHECK(test, !posts_valid_state(7u));
}

static void t_posts_checks_valid_lang(ctest_t *test) {
    char good[2] = {'e', 'n'};
    char upper[2] = {'E', 'n'};
    char digit[2] = {'e', '1'};
    char zero[2] = {0, 0};
    CHECK(test, posts_valid_lang(good));
    CHECK(test, !posts_valid_lang(upper));
    CHECK(test, !posts_valid_lang(digit));
    CHECK(test, !posts_valid_lang(zero));
}

static void t_posts_checks_valid_image_char(ctest_t *test) {
    CHECK(test, posts_valid_image_char((unsigned char)'a'));
    CHECK(test, posts_valid_image_char((unsigned char)'z'));
    CHECK(test, posts_valid_image_char((unsigned char)'0'));
    CHECK(test, posts_valid_image_char((unsigned char)'9'));
    CHECK(test, posts_valid_image_char((unsigned char)'-'));
    CHECK(test, !posts_valid_image_char((unsigned char)'A'));
    CHECK(test, !posts_valid_image_char((unsigned char)'_'));
    CHECK(test, !posts_valid_image_char((unsigned char)'/'));
    CHECK(test, !posts_valid_image_char(0u));
}

static void t_posts_checks_valid_images_accepts_and_refuses(ctest_t *test) {
    char images[128];
    memset(images, 0, sizeof images);
    CHECK(test, posts_valid_images(images, 0u));
    posts_checks_test_set_slot(images, 0u, "square");
    CHECK(test, posts_valid_images(images, 1u));
    posts_checks_test_set_slot(images, 1u, "portrait");
    CHECK(test, posts_valid_images(images, 2u));
    images[64] = 1;
    CHECK(test, !posts_valid_images(images, 2u));
    images[64] = 0;
    images[2] = 'B';
    CHECK(test, !posts_valid_images(images, 1u));
    images[2] = 's';
    CHECK(test, !posts_valid_images(images, 5u));
    memset(images, 0, sizeof images);
    CHECK(test, !posts_valid_images(images, 1u));
}

static void t_posts_checks_valid_draft_fields_channel_bounds(ctest_t *test) {
    editorial_post_drafted draft;
    uint8_t reason = 0;
    posts_checks_test_fill_draft(&draft);
    CHECK(test, posts_valid_draft_fields(&draft, "text", &reason));
    CHECK_EQ_U64(test, reason, 0);
    draft.channel = 0;
    CHECK(test, !posts_valid_draft_fields(&draft, "text", &reason));
    CHECK_EQ_U64(test, reason, 2);
    draft.channel = 16;
    CHECK(test, posts_valid_draft_fields(&draft, "text", &reason));
    draft.channel = 17;
    CHECK(test, !posts_valid_draft_fields(&draft, "text", &reason));
    CHECK_EQ_U64(test, reason, 2);
}

static void t_posts_checks_valid_draft_fields_text_and_image_bounds(ctest_t *test) {
    editorial_post_drafted draft;
    uint8_t reason = 0;
    posts_checks_test_fill_draft(&draft);
    draft.text_bytes = 8193;
    CHECK(test, !posts_valid_draft_fields(&draft, "text", &reason));
    CHECK_EQ_U64(test, reason, 3);
    draft.text_bytes = 1;
    CHECK(test, !posts_valid_draft_fields(&draft, NULL, &reason));
    CHECK_EQ_U64(test, reason, 7);
    draft.text_bytes = 0;
    draft.image_count = 5;
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 4);
}

static void t_posts_checks_valid_draft_fields_zero_ids(ctest_t *test) {
    editorial_post_drafted draft;
    uint8_t reason = 0;
    posts_checks_test_fill_draft(&draft);
    memset(draft.post_id, 0, sizeof draft.post_id);
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
    posts_checks_test_fill_draft(&draft);
    memset(draft.event_id, 0, sizeof draft.event_id);
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
}

static void t_posts_checks_valid_draft_fields_brand_kind_origin(ctest_t *test) {
    editorial_post_drafted draft;
    uint8_t reason = 0;
    posts_checks_test_fill_draft(&draft);
    draft.brand = 0;
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
    posts_checks_test_fill_draft(&draft);
    draft.kind = 4;
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
    posts_checks_test_fill_draft(&draft);
    draft.origin = 3;
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
}

static void t_posts_checks_valid_draft_fields_reserved_lang_image(ctest_t *test) {
    editorial_post_drafted draft;
    uint8_t reason = 0;
    posts_checks_test_fill_draft(&draft);
    draft.reserved[0] = 1;
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
    posts_checks_test_fill_draft(&draft);
    draft.lang[0] = 'E';
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
    posts_checks_test_fill_draft(&draft);
    draft.images[0] = 'B';
    CHECK(test, !posts_valid_draft_fields(&draft, "", &reason));
    CHECK_EQ_U64(test, reason, 7);
}

static void t_posts_checks_reject_with_clears_and_copies_subject(ctest_t *test) {
    editorial_rejected rejected;
    uint8_t subject[16];
    uint8_t zero_subject[16] = {0};
    memset(&rejected, 0x5A, sizeof rejected);
    memset(subject, 0x22, sizeof subject);
    CHECK(test, !posts_reject_with(&rejected, subject, 7u));
    CHECK_EQ_U64(test, rejected.reason, 7);
    CHECK_EQ_MEM(test, rejected.subject, 16, subject, 16);
    CHECK_EQ_MEM(test, rejected.reserved, 7, zero_subject, 7);
    memset(&rejected, 0x5A, sizeof rejected);
    CHECK(test, !posts_reject_with(&rejected, NULL, 3u));
    CHECK_EQ_U64(test, rejected.reason, 3);
    CHECK_EQ_MEM(test, rejected.subject, 16, zero_subject, 16);
    CHECK_EQ_MEM(test, rejected.reserved, 7, zero_subject, 7);
}

static void t_posts_checks_content_hash_v2_pinned_vector(ctest_t *test) {
    static const uint8_t expected[32] = {
        0xC3u, 0x19u, 0x43u, 0x86u, 0x69u, 0x06u, 0x26u, 0xD8u,
        0xD1u, 0x0Du, 0x01u, 0xDAu, 0xF5u, 0xBBu, 0xC0u, 0x52u,
        0xF3u, 0x66u, 0xD6u, 0xE7u, 0xFEu, 0x47u, 0x78u, 0xB5u,
        0x14u, 0x39u, 0xD3u, 0x32u, 0xF5u, 0x71u, 0x01u, 0x49u
    };
    static const char addr[] = "https://media.club.example/e/v1.jpg";
    char images[128];
    core_str_t urls[4];
    posts_content_ref ref;
    uint8_t actual[32];
    memset(images, 0, sizeof images);
    memset(urls, 0, sizeof urls);
    posts_checks_test_set_slot(images, 0u, "poster");
    urls[0] = (core_str_t){addr, 35u};
    memset(&ref, 0, sizeof ref);
    ref.text = "Tonight";
    ref.text_bytes = 7u;
    ref.image_count = 1u;
    ref.images = images;
    ref.image_urls = urls;
    ref.lang[0] = 'e';
    ref.lang[1] = 'n';
    CHECK(test, posts_content_hash(&ref, actual));
    CHECK_EQ_MEM(test, actual, 32, expected, 32);
}

static void t_posts_checks_content_hash_refusals(ctest_t *test) {
    char images[128];
    core_str_t urls[4];
    posts_content_ref ref;
    uint8_t actual[32];
    memset(images, 0, sizeof images);
    memset(urls, 0, sizeof urls);
    posts_checks_test_set_slot(images, 0u, "poster");
    posts_checks_test_basic_ref(&ref, images, urls);
    CHECK(test, !posts_content_hash(NULL, actual));
    CHECK(test, !posts_content_hash(&ref, NULL));
    ref.text_bytes = 8193;
    CHECK(test, !posts_content_hash(&ref, actual));
    ref.text_bytes = 1;
    ref.text = NULL;
    CHECK(test, !posts_content_hash(&ref, actual));
    ref.text = "T";
    ref.image_count = 5;
    CHECK(test, !posts_content_hash(&ref, actual));
    ref.image_count = 1;
    ref.images = NULL;
    CHECK(test, !posts_content_hash(&ref, actual));
}

static void t_posts_checks_content_hash_url_bounds(ctest_t *test) {
    static const char sample_url[] = "https://media.club.example/sample";
    char images[128];
    core_str_t urls[4];
    posts_content_ref ref;
    uint8_t actual[32];
    memset(images, 0, sizeof images);
    memset(urls, 0, sizeof urls);
    posts_checks_test_set_slot(images, 0u, "poster");
    posts_checks_test_basic_ref(&ref, images, urls);
    urls[0] = (core_str_t){sample_url, 7u};
    CHECK(test, posts_content_hash(&ref, actual));
    urls[0] = (core_str_t){sample_url, 257u};
    CHECK(test, !posts_content_hash(&ref, actual));
    urls[0] = (core_str_t){NULL, 1u};
    CHECK(test, !posts_content_hash(&ref, actual));
}

static void t_posts_checks_content_hash_legacy_matches_v1(ctest_t *test) {
    static const char addr[] = "https://media.club.example/e/v1.jpg";
    char images[128];
    core_str_t urls[4];
    posts_content_ref ref;
    uint8_t expected[32];
    uint8_t actual[32];
    memset(images, 0, sizeof images);
    memset(urls, 0, sizeof urls);
    posts_checks_test_set_slot(images, 0u, "poster");
    urls[0] = (core_str_t){addr, 35u};
    posts_checks_test_basic_ref(&ref, images, urls);
    CHECK(test, posts_checks_test_v1_expected(&ref, expected));
    CHECK(test, posts_content_hash_legacy(&ref, actual));
    CHECK_EQ_MEM(test, actual, 32, expected, 32);
    CHECK(test, !posts_content_hash_legacy(NULL, actual));
    CHECK(test, !posts_content_hash_legacy(&ref, NULL));
    ref.text_bytes = 8193;
    CHECK(test, !posts_content_hash_legacy(&ref, actual));
}

static void t_posts_checks_content_hash_legacy_ignores_urls(ctest_t *test) {
    static const char addr_a[] = "https://media.club.example/e/a.jpg";
    static const char addr_b[] = "https://media.club.example/e/b.jpg";
    char images[128];
    core_str_t urls_a[4];
    core_str_t urls_b[4];
    posts_content_ref ref_a;
    posts_content_ref ref_b;
    uint8_t hash_a[32];
    uint8_t hash_b[32];
    memset(images, 0, sizeof images);
    memset(urls_a, 0, sizeof urls_a);
    memset(urls_b, 0, sizeof urls_b);
    posts_checks_test_set_slot(images, 0u, "poster");
    urls_a[0] = (core_str_t){addr_a, 35u};
    urls_b[0] = (core_str_t){addr_b, 35u};
    posts_checks_test_basic_ref(&ref_a, images, urls_a);
    posts_checks_test_basic_ref(&ref_b, images, urls_b);
    CHECK(test, posts_content_hash_legacy(&ref_a, hash_a));
    CHECK(test, posts_content_hash_legacy(&ref_b, hash_b));
    CHECK_EQ_MEM(test, hash_a, 32, hash_b, 32);
}

static void t_posts_checks_can_draft(ctest_t *test) {
    static const uint8_t allowed_states[] = {1u, 2u, 5u};
    for (size_t index = 0; index < sizeof allowed_states; index++) {
        CHECK(test, posts_can_draft(allowed_states[index], 1u));
        CHECK(test, posts_can_draft(allowed_states[index], 2u));
    }
    CHECK(test, posts_can_draft(6u, 2u));
    CHECK(test, !posts_can_draft(6u, 1u));
    CHECK(test, !posts_can_draft(1u, 3u));
    CHECK(test, !posts_can_draft(3u, 2u));
    CHECK(test, !posts_can_draft(4u, 2u));
    CHECK(test, !posts_can_draft(0u, 1u));
}

static void t_posts_checks_can_stale(ctest_t *test) {
    static const uint8_t system_states[] = {1u, 3u, 4u};
    for (size_t index = 0; index < sizeof system_states; index++) {
        CHECK(test, posts_can_stale(system_states[index], 1u));
        CHECK(test, !posts_can_stale(system_states[index], 2u));
        CHECK(test, !posts_can_stale(system_states[index], 3u));
    }
    CHECK(test, !posts_can_stale(2u, 1u));
    CHECK(test, !posts_can_stale(5u, 1u));
    CHECK(test, !posts_can_stale(6u, 1u));
    CHECK(test, !posts_can_stale(0u, 1u));
}

static void t_posts_checks_can_approve(ctest_t *test) {
    CHECK(test, posts_can_approve(1u, 2u));
    CHECK(test, !posts_can_approve(1u, 1u));
    CHECK(test, !posts_can_approve(1u, 3u));
    CHECK(test, !posts_can_approve(2u, 2u));
    CHECK(test, !posts_can_approve(3u, 2u));
    CHECK(test, !posts_can_approve(4u, 2u));
    CHECK(test, !posts_can_approve(5u, 2u));
    CHECK(test, !posts_can_approve(6u, 2u));
}

static void t_posts_checks_can_reject(ctest_t *test) {
    CHECK(test, posts_can_reject(1u, 1u));
    CHECK(test, posts_can_reject(1u, 2u));
    CHECK(test, !posts_can_reject(1u, 3u));
    CHECK(test, !posts_can_reject(2u, 2u));
    CHECK(test, !posts_can_reject(3u, 2u));
    CHECK(test, !posts_can_reject(4u, 2u));
    CHECK(test, !posts_can_reject(5u, 2u));
    CHECK(test, !posts_can_reject(6u, 2u));
}

static void t_posts_checks_can_withdraw(ctest_t *test) {
    static const uint8_t allowed_states[] = {1u, 2u, 3u, 4u};
    for (size_t index = 0; index < sizeof allowed_states; index++) {
        CHECK(test, posts_can_withdraw(allowed_states[index], 1u));
        CHECK(test, posts_can_withdraw(allowed_states[index], 2u));
        CHECK(test, !posts_can_withdraw(allowed_states[index], 3u));
    }
    CHECK(test, !posts_can_withdraw(5u, 2u));
    CHECK(test, !posts_can_withdraw(6u, 2u));
}

static void t_posts_checks_can_schedule_approved(ctest_t *test) {
    CHECK(test, posts_can_schedule(3u, 1u));
    CHECK(test, posts_can_schedule(3u, 2u));
    CHECK(test, !posts_can_schedule(3u, 3u));
    CHECK(test, !posts_can_schedule(1u, 2u));
    CHECK(test, !posts_can_schedule(2u, 2u));
    CHECK(test, !posts_can_schedule(5u, 2u));
    CHECK(test, !posts_can_schedule(6u, 2u));
}

static void t_posts_checks_can_schedule_scheduled(ctest_t *test) {
    CHECK(test, posts_can_schedule(4u, 2u));
    CHECK(test, !posts_can_schedule(4u, 1u));
    CHECK(test, !posts_can_schedule(4u, 3u));
    CHECK(test, !posts_can_schedule(0u, 2u));
}

static void t_posts_checks_reason_text_maps_every_code(ctest_t *test) {
    CHECK_EQ_STR(test, posts_reason_text(0), "ok");
    CHECK_EQ_STR(test, posts_reason_text(1), "posts list is full");
    CHECK_EQ_STR(test, posts_reason_text(2), "channel must be between 1 and 16");
    CHECK_EQ_STR(test, posts_reason_text(3), "text exceeds 8192 bytes");
    CHECK_EQ_STR(test, posts_reason_text(4), "too many images (max 4)");
    CHECK_EQ_STR(test, posts_reason_text(5), "source event has a cut field and cannot be approved");
    CHECK_EQ_STR(test, posts_reason_text(6), "transition is not allowed for the current post state");
    CHECK_EQ_STR(test, posts_reason_text(7), "request violates an editorial rule");
    CHECK_EQ_STR(test, posts_reason_text(99), "unknown rejection reason");
}

static void t_posts_checks_stale_text_names_edit_for_approve_only(ctest_t *test) {
    CHECK_EQ_STR(test, posts_stale_text(3u, 2u, 6u),
                 "Refused: this draft is stale; use edit to make a new revision, then approve that one.");
    for (uint8_t value = 0; value < 32u; value++) {
        CHECK(test, value == 3u || posts_stale_text(value, 2u, 6u) == NULL);
        CHECK(test, value == 2u || posts_stale_text(3u, value, 6u) == NULL);
        CHECK(test, value == 6u || posts_stale_text(3u, 2u, value) == NULL);
    }
}

static void t_posts_checks_edit_of_a_planned_post_names_the_step_before(ctest_t *test) {
    static const char words[] = "Refused: an approved or planned post cannot be edited. Withdraw it first, then call edit, approve"
                                " it and schedule it again.";
    CHECK_EQ_STR(test, posts_stale_text(POSTING_TOOL_EDIT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_REJECTED_BAD_TRANSITION), words);
    CHECK_EQ_STR(test, posts_stale_text(POSTING_TOOL_EDIT, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_REJECTED_BAD_TRANSITION), words);
    CHECK(test, posts_stale_text(POSTING_TOOL_EDIT, EDITORIAL_POST_DRAFT, EDITORIAL_REJECTED_BAD_TRANSITION) == NULL);
    CHECK(test, posts_stale_text(POSTING_TOOL_EDIT, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_REJECTED_BAD_RULE) == NULL);
}

static void t_posts_checks_a_closed_post_says_what_became_of_it(ctest_t *test) {
    static const char *const words[3][7] = {
        {NULL, NULL, NULL, "approved already", "approved already", "was rejected", "was withdrawn"},
        {NULL, NULL, "is stale", "approved already", "approved already", "rejected already", "withdrawn already"},
        {NULL, NULL, NULL, NULL, NULL, "was rejected", "withdrawn already"}};
    static const uint8_t actions[3] = {POSTING_TOOL_APPROVE, POSTING_TOOL_REJECT, POSTING_TOOL_WITHDRAW};
    for (uint32_t cell = 0; cell < 21u; cell++) {
        const uint8_t action = actions[cell / 7u];
        const uint8_t state = (uint8_t)(cell % 7u);
        const char *said = posts_closed_text(action, state, EDITORIAL_REJECTED_BAD_TRANSITION);
        const char *wanted = words[cell / 7u][state];
        CHECK_EQ_U64(test, said != NULL, wanted != NULL);
        CHECK(test, said == NULL || wanted == NULL || strstr(said, wanted) != NULL);
        CHECK(test, posts_closed_text(action, state, EDITORIAL_REJECTED_BAD_RULE) == NULL);
        CHECK(test, posts_closed_text(POSTING_TOOL_SCHEDULE, state, EDITORIAL_REJECTED_BAD_TRANSITION) == NULL);
    }
}

CTEST_SUITE("posts_checks",
            {"a_closed_post_says_what_became_of_it", t_posts_checks_a_closed_post_says_what_became_of_it},
            {"edit_of_a_planned_post_names_the_step_before", t_posts_checks_edit_of_a_planned_post_names_the_step_before},
            {"is_zero", t_posts_checks_is_zero},
            {"valid_state", t_posts_checks_valid_state},
            {"valid_lang", t_posts_checks_valid_lang},
            {"valid_image_char", t_posts_checks_valid_image_char},
            {"valid_images_accepts_and_refuses", t_posts_checks_valid_images_accepts_and_refuses},
            {"valid_draft_fields_channel_bounds", t_posts_checks_valid_draft_fields_channel_bounds},
            {"valid_draft_fields_text_and_image_bounds",
             t_posts_checks_valid_draft_fields_text_and_image_bounds},
            {"valid_draft_fields_zero_ids", t_posts_checks_valid_draft_fields_zero_ids},
            {"valid_draft_fields_brand_kind_origin", t_posts_checks_valid_draft_fields_brand_kind_origin},
            {"valid_draft_fields_reserved_lang_image", t_posts_checks_valid_draft_fields_reserved_lang_image},
            {"reject_with_clears_and_copies_subject", t_posts_checks_reject_with_clears_and_copies_subject},
            {"content_hash_v2_pinned_vector", t_posts_checks_content_hash_v2_pinned_vector},
            {"content_hash_refusals", t_posts_checks_content_hash_refusals},
            {"content_hash_url_bounds", t_posts_checks_content_hash_url_bounds},
            {"content_hash_legacy_matches_v1", t_posts_checks_content_hash_legacy_matches_v1},
            {"content_hash_legacy_ignores_urls", t_posts_checks_content_hash_legacy_ignores_urls},
            {"can_draft", t_posts_checks_can_draft},
            {"can_stale", t_posts_checks_can_stale},
            {"can_approve", t_posts_checks_can_approve},
            {"can_reject", t_posts_checks_can_reject},
            {"can_withdraw", t_posts_checks_can_withdraw},
            {"can_schedule_approved", t_posts_checks_can_schedule_approved},
            {"can_schedule_scheduled", t_posts_checks_can_schedule_scheduled},
            {"reason_text_maps_every_code", t_posts_checks_reason_text_maps_every_code},
            {"stale_text_names_edit_for_approve_only", t_posts_checks_stale_text_names_edit_for_approve_only})
