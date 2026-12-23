#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_book/posting_book_verdict.h"

static posting_book_post verdict_test_posts[POSTING_BOOK_POSTS];
static posting_content_approval verdict_test_found;

static posting_book_post *verdict_test_post(void) {
    memset(verdict_test_posts, 0, sizeof verdict_test_posts);
    memset(&verdict_test_found, 0, sizeof verdict_test_found);
    verdict_test_posts[5] = (posting_book_post){.post_id = {1}, .event_id = {7}, .event_start_utc = 100, .revision = 3, .used = 1, .has_approval = 1,
                                                .state = POSTING_BOOK_POST_APPROVED, .approval_form = PC_FORM_SEND, .approved_hash = {9}};
    verdict_test_found.has_hash = 1;
    verdict_test_found.hash[0] = 9;
    return &verdict_test_posts[5];
}

static void t_verdict_names_why_an_edit_may_not_go(ctest_t *test) {
    posting_book_post *post = verdict_test_post();
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_OK);
    verdict_test_found.around[15] = 1;
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_CONTENT_CHANGED);
    verdict_test_found.around[15] = 0;
    verdict_test_found.hash[0] = 8;
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_CONTENT_CHANGED);
    verdict_test_found.event_why = POSTING_APPROVAL_EVENT_MOVED;
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_EVENT_MOVED);
    verdict_test_found.current.len = 1;
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_BUTTON_CHANGED);
    post->approval_form = PC_FORM_OLD;
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_OLD_FORM);
    post->state = POSTING_BOOK_POST_STALE;
    CHECK_EQ_U64(test, posting_book_edit_why(post, &verdict_test_found), POSTING_APPROVAL_NOT_APPROVED);
}

static void t_verdict_copies_what_the_row_knows(ctest_t *test) {
    posting_book_post *post = verdict_test_post();
    post->approval_form = PC_FORM_EDIT;
    post->older_live = 1;
    verdict_test_found.marks = 1;
    posting_book_note_post(post, true, &verdict_test_found);
    CHECK_EQ_U64(test, verdict_test_found.revision, 3);
    CHECK_EQ_U64(test, verdict_test_found.for_edit, POSTING_CONTENT_EDIT_WITH_EVENT);
    CHECK_EQ_U64(test, verdict_test_found.can_edit, 1);
    CHECK_EQ_U64(test, verdict_test_found.older_live, 1);
    CHECK_EQ_U64(test, verdict_test_found.marks, 0);
    CHECK_EQ_U64(test, verdict_test_found.approve_again, 0);
    CHECK_EQ_I64(test, posting_book_start_of(&verdict_test_found), 100);
    verdict_test_found.event_start_utc = 200;
    CHECK_EQ_I64(test, posting_book_start_of(&verdict_test_found), 200);
}

static void t_verdict_offers_a_stale_post_again_after_new_settings(ctest_t *test) {
    posting_book_post *post = verdict_test_post();
    post->state = POSTING_BOOK_POST_STALE;
    post->lost_why = POSTING_APPROVAL_SETUP_CHANGED;
    posting_book_note_post(post, false, &verdict_test_found);
    CHECK_EQ_U64(test, verdict_test_found.approve_again, 1);
    post->lost_why = POSTING_APPROVAL_EVENT_MOVED;
    posting_book_note_post(post, false, &verdict_test_found);
    CHECK_EQ_U64(test, verdict_test_found.approve_again, 0);
}

static void t_verdict_knows_what_waits_and_whose_pictures(ctest_t *test) {
    posting_book_post *post = verdict_test_post();
    CHECK(test, posting_book_waits_to_go(post));
    CHECK_EQ_U64(test, posting_book_pictures_kind(post), POSTING_ROUTE_PICTURES_NONE);
    post->image_count = 1;
    CHECK_EQ_U64(test, posting_book_pictures_kind(post), POSTING_ROUTE_PICTURES_CALENDAR);
    posting_approval_mark_no_event(post->event_id);
    CHECK_EQ_U64(test, posting_book_pictures_kind(post), POSTING_ROUTE_PICTURES_OWN);
    post->is_live = 1;
    CHECK(test, !posting_book_waits_to_go(post));
}

static void t_verdict_finds_the_post_that_names_an_event(ctest_t *test) {
    static const uint8_t event_id[POSTING_BOOK_ID_BYTES] = {7};
    static const uint8_t other_id[POSTING_BOOK_ID_BYTES] = {8};
    posting_book_post *post = verdict_test_post();
    CHECK(test, posting_book_event_is_pinned(verdict_test_posts, event_id));
    CHECK(test, !posting_book_event_is_pinned(verdict_test_posts, other_id));
    post->used = 0;
    CHECK(test, !posting_book_event_is_pinned(verdict_test_posts, event_id));
}

static void t_verdict_shows_the_half_with_title_and_end(ctest_t *test) {
    static posting_content_approval found;
    uint8_t shown[POSTING_BOOK_HASH_BYTES] = {0};
    memset(found.hash, 1, sizeof found.hash);
    memset(found.around, 2, sizeof found.around);
    posting_book_shown_hash(&found, shown);
    for (uint32_t index = 0; index < POSTING_BOOK_HASH_BYTES; index++) {
        CHECK_EQ_U64(test, shown[index], index < POSTING_BOOK_AROUND_BYTES ? 1 : 2);
    }
}

static void t_verdict_shows_another_hash_for_a_correction(ctest_t *test) {
    static posting_content_approval found;
    uint8_t anew[POSTING_BOOK_HASH_BYTES] = {0};
    uint8_t change[POSTING_BOOK_HASH_BYTES] = {0};
    memset(found.hash, 1, sizeof found.hash);
    memset(found.around, 2, sizeof found.around);
    posting_book_shown_hash(&found, anew);
    found.edits_live = 1;
    posting_book_shown_hash(&found, change);
    CHECK_EQ_I64(test, memcmp(anew, change, POSTING_BOOK_AROUND_BYTES), 0);
    for (uint32_t index = POSTING_BOOK_AROUND_BYTES; index < POSTING_BOOK_HASH_BYTES; index++) CHECK(test, anew[index] != change[index]);
}

CTEST_SUITE("posting_book_verdict",
            {"names_why_an_edit_may_not_go", t_verdict_names_why_an_edit_may_not_go},
            {"copies_what_the_row_knows", t_verdict_copies_what_the_row_knows},
            {"offers_a_stale_post_again_after_new_settings", t_verdict_offers_a_stale_post_again_after_new_settings},
            {"knows_what_waits_and_whose_pictures", t_verdict_knows_what_waits_and_whose_pictures},
            {"shows_the_half_with_title_and_end", t_verdict_shows_the_half_with_title_and_end},
            {"shows_another_hash_for_a_correction", t_verdict_shows_another_hash_for_a_correction},
            {"finds_the_post_that_names_an_event", t_verdict_finds_the_post_that_names_an_event})
