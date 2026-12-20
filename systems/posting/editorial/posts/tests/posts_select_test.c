#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts/tests/posts_helpers.h"

static void t_find_text_and_note_of_post(ctest_t *test) {
    uint8_t post_id[16];
    uint8_t missing_id[16];
    posts_draft_req draft = test_draft_req(10, 1, POSTS_ACTOR_SYSTEM, "Night line");
    posts_reject_req reject = test_reject_req(10, 1, POSTS_ACTOR_PERSON, "Needs edits");
    core_str_t text;
    core_str_t note;
    test_reset();
    CHECK(test, test_fold_draft(&draft, 1000, 1));
    CHECK(test, test_fold_note(EDITORIAL_POST_REJECTED, &reject.fact, sizeof reject.fact, reject.note));
    test_make_id(post_id, 0xA0, 10);
    test_make_id(missing_id, 0xA0, 99);
    CHECK(test, posts_find(&test_state, post_id) != NULL);
    CHECK(test, posts_find(&test_state, missing_id) == NULL);
    text = posts_text_of(&test_state, post_id);
    note = posts_note_of(&test_state, post_id);
    CHECK_EQ_MEM(test, text.ptr, text.len, "Night line", 10);
    CHECK_EQ_MEM(test, note.ptr, note.len, "Needs edits", 11);
}

static posts_draft_req sel_first;
static posts_draft_req sel_second;
static posts_draft_req sel_other;

static void t_posts_for_event_groups_matching_posts(ctest_t *test) {
    uint8_t event_id[16];
    const posts_entry *list[4];
    sel_first = test_draft_req(1, 1, POSTS_ACTOR_SYSTEM, "Channel one");
    sel_second = test_draft_req(2, 1, POSTS_ACTOR_SYSTEM, "Channel two");
    sel_other = test_draft_req(3, 1, POSTS_ACTOR_SYSTEM, "Other event");
    test_make_id(event_id, 0xE0, 55);
    memcpy(sel_first.fact.event_id, event_id, 16);
    memcpy(sel_second.fact.event_id, event_id, 16);
    sel_second.fact.channel = 2;
    test_reset();
    CHECK(test, test_fold_draft(&sel_first, 1000, 1));
    CHECK(test, test_fold_draft(&sel_second, 1001, 2));
    CHECK(test, test_fold_draft(&sel_other, 1002, 3));
    CHECK_EQ_U64(test, posts_for_event(&test_state, event_id, list, 4), 2);
    CHECK_EQ_U64(test, posts_for_event(&test_state, event_id, list, 1), 2);
    CHECK_EQ_U64(test, list[0]->channel, 1);
}

static void t_waiting_approval_is_oldest_first_and_paginated(ctest_t *test) {
    const posts_entry *items[2];
    posts_page page_one = {.offset = 0, .limit = 2, .items = items};
    posts_page page_two = {.offset = 2, .limit = 2, .items = items};
    posts_page page_past = {.offset = 10, .limit = 2, .items = items};
    size_t total = 0;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 3000, 3));
    CHECK(test, test_seed_state(2, 2, 1000, 1));
    CHECK(test, test_seed_state(3, 1, 2000, 2));
    CHECK(test, test_seed_state(4, 3, 500, 4));
    CHECK(test, test_seed_state(5, 5, 400, 5));
    CHECK_EQ_U64(test, posts_waiting_approval(&test_state, &page_one, &total), 2);
    CHECK_EQ_U64(test, total, 3);
    CHECK_EQ_I64(test, items[0]->created_us, 1000);
    CHECK_EQ_I64(test, items[1]->created_us, 2000);
    CHECK_EQ_U64(test, posts_waiting_approval(&test_state, &page_two, &total), 1);
    CHECK_EQ_I64(test, items[0]->created_us, 3000);
    CHECK_EQ_U64(test, posts_waiting_approval(&test_state, &page_past, &total), 0);
    CHECK_EQ_U64(test, total, 3);
}

static void t_approved_or_scheduled_selector_filters_and_pages(ctest_t *test) {
    const posts_entry *items[4];
    posts_page page = {.offset = 0, .limit = 4, .items = items};
    size_t total = 0;
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    CHECK(test, test_seed_state(2, 3, 2000, 2));
    CHECK(test, test_seed_state(3, 4, 1500, 3));
    CHECK(test, test_seed_state(4, 6, 500, 4));
    CHECK_EQ_U64(test, posts_approved_or_scheduled(&test_state, &page, &total), 2);
    CHECK_EQ_U64(test, total, 2);
    CHECK_EQ_U64(test, items[0]->state, 4);
    CHECK_EQ_U64(test, items[1]->state, 3);
}

static void t_why_not_approvable_reports_reason_codes(ctest_t *test) {
    uint8_t draft_id[16];
    uint8_t stale_id[16];
    uint8_t missing_id[16];
    posts_cut_check unused = {.cut_mask = 0x0010, .used_fields = 0x0002, .has_used_fields = 1};
    posts_cut_check used = {.cut_mask = 0x0010, .used_fields = 0x0012, .has_used_fields = 1};
    test_reset();
    CHECK(test, test_seed_state(1, 1, 1000, 1));
    CHECK(test, test_seed_state(2, 2, 1001, 2));
    test_make_id(draft_id, 0xA0, 1);
    test_make_id(stale_id, 0xA0, 2);
    test_make_id(missing_id, 0xA0, 99);
    CHECK_EQ_U64(test, posts_why_not_approvable(&test_state, draft_id, 0), 0);
    CHECK_EQ_U64(test, posts_why_not_approvable(&test_state, draft_id, 0x0010), 5);
    CHECK_EQ_U64(test, posts_why_not_approvable_for(&test_state, draft_id, &unused), 0);
    CHECK_EQ_U64(test, posts_why_not_approvable_for(&test_state, draft_id, &used), 5);
    CHECK_EQ_U64(test, posts_why_not_approvable(&test_state, stale_id, 0), 6);
    CHECK_EQ_U64(test, posts_why_not_approvable(&test_state, missing_id, 0), 6);
}

static void t_reason_text_maps_every_code_to_plain_sentence(ctest_t *test) {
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

CTEST_SUITE("posts_select",
            {"find_text_and_note_of_post", t_find_text_and_note_of_post},
            {"posts_for_event_groups_matching_posts", t_posts_for_event_groups_matching_posts},
            {"waiting_approval_is_oldest_first_and_paginated", t_waiting_approval_is_oldest_first_and_paginated},
            {"approved_or_scheduled_selector_filters_and_pages",
             t_approved_or_scheduled_selector_filters_and_pages},
            {"why_not_approvable_reports_reason_codes", t_why_not_approvable_reports_reason_codes},
            {"reason_text_maps_every_code_to_plain_sentence", t_reason_text_maps_every_code_to_plain_sentence})
