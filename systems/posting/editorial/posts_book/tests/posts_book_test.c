#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts_book/posts_book_fold.h"

enum { BOOK_NOW_S = 2000, BOOK_LAST = POSTS_CAP - 1, BOOK_LAST_ROW = POSTS_EVENTS_CAP - 1 };

static posts_state book_state;

static posts_entry *book_put(ctest_t *test, size_t slot, uint8_t number, uint8_t state) {
    static const char text[] = "Evening";
    posts_entry *entry = &book_state.entries[slot];
    *entry = (posts_entry){.state = state, .channel = 1u, .post_id = {0xA0, number}, .event_id = {0xE0, number},
                           .text_bytes = sizeof text - 1u, .created_us = 1000};
    memcpy(book_state.texts[slot], text, sizeof text - 1u);
    CHECK(test, posts_entry_hash(&book_state, slot, entry->content_hash));
    return entry;
}

static posting_event_fact book_fact(const uint8_t *event_id, int64_t end_utc, int64_t time_s) {
    return (posting_event_fact){.event_id = event_id, .source_seq = 9u, .time_us = time_s * 1000000, .end_utc = end_utc, .kind = POSTING_EVENT_CORE};
}

static void book_fill_rows(uint32_t end_s) {
    posts_init(&book_state);
    book_state.times.has_newest = 1u;
    book_state.times.newest_us = (int64_t)BOOK_NOW_S * 1000000;
    for (uint32_t row = 0; row < POSTS_EVENTS_CAP; row++) {
        book_state.events[row] = (posts_event_images){.event_id = {0xE1, (uint8_t)(row & UINT8_MAX), (uint8_t)(row >> 8)},
                                                   .used = 1u, .order = row + 1u, .event_end_s = end_s};
    }
}

static void t_posts_book_the_last_places_are_read(ctest_t *test) {
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, BOOK_LAST, 1u, EDITORIAL_POST_DRAFT);
    CHECK(test, posts_find(&book_state, entry->post_id) == entry);
    CHECK_EQ_U64(test, posts_find_slot(&book_state, entry->post_id).index, BOOK_LAST);
    book_state.events[BOOK_LAST_ROW] = (posts_event_images){.event_id = {0xE0, 1u}, .used = 1u};
    CHECK_EQ_U64(test, posts_find_event_images(&book_state, entry->event_id), BOOK_LAST_ROW);
}

static void t_posts_book_the_longest_text_and_note_are_read(ctest_t *test) {
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_DRAFT);
    entry->text_bytes = EDITORIAL_TEXT_MAX;
    entry->note_bytes = EDITORIAL_NOTE_MAX;
    CHECK_EQ_U64(test, posts_text_of(&book_state, entry->post_id).len, EDITORIAL_TEXT_MAX);
    CHECK_EQ_U64(test, posts_note_of(&book_state, entry->post_id).len, EDITORIAL_NOTE_MAX);
    entry->text_bytes = EDITORIAL_TEXT_MAX + 1;
    entry->note_bytes = EDITORIAL_NOTE_MAX + 1;
    CHECK_EQ_U64(test, posts_text_of(&book_state, entry->post_id).len, 0);
    CHECK_EQ_U64(test, posts_note_of(&book_state, entry->post_id).len, 0);
}

static void t_posts_book_a_short_list_is_not_overrun(ctest_t *test) {
    const posts_entry *list[2] = {NULL, NULL};
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_DRAFT);
    memcpy(book_put(test, 1, 2u, EDITORIAL_POST_DRAFT)->event_id, entry->event_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, posts_for_event(&book_state, entry->event_id, list, 1), 2);
    CHECK(test, list[0] == entry);
    CHECK(test, list[1] == NULL);
}

static void t_posts_book_the_same_time_is_ordered_by_the_log(ctest_t *test) {
    const posts_entry *list[2] = {NULL, NULL};
    posts_page page = {.offset = 0, .limit = 2, .items = list};
    size_t total = 0;
    posts_init(&book_state);
    book_put(test, 0, 1u, EDITORIAL_POST_DRAFT)->created_seq = 8u;
    book_put(test, 1, 2u, EDITORIAL_POST_DRAFT)->created_seq = 7u;
    CHECK_EQ_U64(test, posts_waiting_approval(&book_state, &page, &total), 2);
    CHECK_EQ_U64(test, total, 2);
    CHECK(test, list[0] == &book_state.entries[1]);
    CHECK(test, list[1] == &book_state.entries[0]);
}

static void t_posts_book_a_damaged_post_is_not_approvable(ctest_t *test) {
    static const uint8_t missing[EDITORIAL_ID_BYTES] = {0xA0, 9u};
    uint8_t hash[EDITORIAL_HASH_BYTES];
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_DRAFT);
    CHECK_EQ_U64(test, posts_why_not_approvable(&book_state, entry->post_id, 0), POSTS_NO_REASON);
    entry->channel = 0;
    CHECK_EQ_U64(test, posts_why_not_approvable(&book_state, entry->post_id, 0), EDITORIAL_REJECTED_BAD_CHANNEL);
    entry->channel = 1u;
    entry->content_hash[0] ^= 1u;
    CHECK_EQ_U64(test, posts_why_not_approvable(&book_state, entry->post_id, 0), EDITORIAL_REJECTED_BAD_RULE);
    CHECK(test, posts_post_content_hash(&book_state, entry->post_id, hash));
    CHECK(test, !posts_post_content_hash(&book_state, missing, hash));
}

static void t_posts_book_a_cut_counts_only_for_a_used_field(ctest_t *test) {
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_DRAFT);
    entry->has_used_fields = 1u;
    entry->used_fields = 1u;
    CHECK_EQ_U64(test, posts_why_not_approvable(&book_state, entry->post_id, 1u), EDITORIAL_REJECTED_CUT_FIELD);
    CHECK_EQ_U64(test, posts_why_not_approvable(&book_state, entry->post_id, 2u), POSTS_NO_REASON);
}

static void t_posts_book_an_approval_needs_a_person_and_the_same_content(ctest_t *test) {
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_APPROVED_STATE);
    entry->hash_version = POSTS_HASH_V2;
    memcpy(entry->approved_hash, entry->content_hash, EDITORIAL_HASH_BYTES);
    CHECK(test, !posts_approval_intact(&book_state, 0));
    entry->approver = 7u;
    CHECK(test, posts_approval_intact(&book_state, 0));
    entry->content_hash[0] ^= 1u;
    CHECK(test, !posts_approval_intact(&book_state, 0));
    entry->hash_version = POSTS_HASH_V1;
    CHECK(test, posts_entry_hash_legacy(&book_state, 0, entry->approved_hash));
    CHECK(test, posts_approval_intact(&book_state, 0));
}

static void t_posts_book_a_past_event_takes_a_row_that_ended_with_it(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {0xE0, 1u};
    posting_event_fact fact = book_fact(event_id, 100, BOOK_NOW_S);
    const posts_event_images *row;
    book_fill_rows(100u);
    CHECK(test, posting_event_times_take(&book_state.times, &fact));
    row = posts_row_for_event(&book_state, &fact);
    CHECK(test, row != NULL);
    if (row != NULL) CHECK_EQ_U64(test, row->event_end_s, 100);
    book_fill_rows(101u);
    CHECK(test, posting_event_times_take(&book_state.times, &fact));
    CHECK(test, posts_row_for_event(&book_state, &fact) == NULL);
}

static void t_posts_book_late_news_of_a_coming_event_takes_a_row(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {0xE0, 1u};
    posting_event_fact fact = book_fact(event_id, BOOK_NOW_S + 100, BOOK_NOW_S - 10);
    book_fill_rows(0);
    CHECK(test, posting_event_times_take(&book_state.times, &fact));
    CHECK(test, posting_event_times_is_late(&book_state.times, fact.time_us));
    CHECK(test, posts_row_for_event(&book_state, &fact) == &book_state.events[0]);
    CHECK_EQ_U64(test, book_state.events[0].event_end_s, BOOK_NOW_S + 100);
}

static void t_posts_book_only_late_news_of_a_past_event_is_old(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {0xE0, 1u};
    static const uint8_t other_id[EDITORIAL_ID_BYTES] = {0xE0, 2u};
    posting_event_fact fact = book_fact(event_id, 100, BOOK_NOW_S);
    posting_event_fact other = book_fact(other_id, 100, BOOK_NOW_S - 10);
    book_fill_rows(0);
    CHECK(test, posting_event_times_take(&book_state.times, &fact));
    CHECK(test, !posts_is_old_news(&book_state, &fact));
    CHECK(test, !posts_is_old_news(&book_state, &other));
    fact.time_us = other.time_us;
    CHECK(test, posts_is_old_news(&book_state, &fact));
}

static void t_posts_book_a_removed_event_gets_no_row(ctest_t *test) {
    static const uint8_t event_id[EDITORIAL_ID_BYTES] = {0xE0, 1u};
    posting_event_fact fact = book_fact(event_id, 0, BOOK_NOW_S);
    posts_init(&book_state);
    fact.kind = POSTING_EVENT_REMOVED;
    CHECK(test, posting_event_times_take(&book_state.times, &fact));
    CHECK_EQ_U64(test, posting_event_times_phase(&book_state.times, event_id), POSTING_EVENT_ENDED);
    CHECK(test, posts_row_for_event(&book_state, &fact) == NULL);
}

static void t_posts_book_a_row_that_goes_changes_the_hash_of_its_post(ctest_t *test) {
    static const char url[] = "https://media.example.test/poster.jpg";
    uint8_t before[EDITORIAL_HASH_BYTES];
    posts_event_images *row = &book_state.events[0];
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_DRAFT);
    *row = (posts_event_images){.event_id = {0xE0, 1u}, .used = 1u, .count = 1u};
    row->images[0] = (posting_pictures_image){.var_len = 6u, .url_len = sizeof url - 1u, .variant = "poster"};
    memcpy(row->images[0].url, url, sizeof url - 1u);
    entry->image_count = 1u;
    memcpy(entry->images, "poster", 6u);
    posts_refresh_event_hashes(&book_state, entry->event_id);
    memcpy(before, entry->content_hash, sizeof before);
    posts_clear_row(&book_state, row);
    CHECK_EQ_U64(test, row->used, 0);
    CHECK(test, memcmp(before, entry->content_hash, sizeof before) != 0);
}

static void t_posts_book_a_row_with_too_many_pictures_shows_none(ctest_t *test) {
    posts_entry *entry;
    posts_init(&book_state);
    entry = book_put(test, 0, 1u, EDITORIAL_POST_DRAFT);
    book_state.events[0] = (posts_event_images){.event_id = {0xE0, 1u}, .used = 1u, .count = POSTING_PICTURES_PER_EVENT};
    CHECK_EQ_U64(test, posts_pictures_of(&book_state, entry).count, POSTING_PICTURES_PER_EVENT);
    book_state.events[0].count = POSTING_PICTURES_PER_EVENT + 1;
    CHECK_EQ_U64(test, posts_pictures_of(&book_state, entry).count, 0);
}

CTEST_SUITE("posts_book",
            {"the_last_places_are_read", t_posts_book_the_last_places_are_read},
            {"the_longest_text_and_note_are_read", t_posts_book_the_longest_text_and_note_are_read},
            {"a_short_list_is_not_overrun", t_posts_book_a_short_list_is_not_overrun},
            {"the_same_time_is_ordered_by_the_log", t_posts_book_the_same_time_is_ordered_by_the_log},
            {"a_damaged_post_is_not_approvable", t_posts_book_a_damaged_post_is_not_approvable},
            {"a_cut_counts_only_for_a_used_field", t_posts_book_a_cut_counts_only_for_a_used_field},
            {"an_approval_needs_a_person_and_the_same_content", t_posts_book_an_approval_needs_a_person_and_the_same_content},
            {"a_past_event_takes_a_row_that_ended_with_it", t_posts_book_a_past_event_takes_a_row_that_ended_with_it},
            {"late_news_of_a_coming_event_takes_a_row", t_posts_book_late_news_of_a_coming_event_takes_a_row},
            {"only_late_news_of_a_past_event_is_old", t_posts_book_only_late_news_of_a_past_event_is_old},
            {"a_removed_event_gets_no_row", t_posts_book_a_removed_event_gets_no_row},
            {"a_row_that_goes_changes_the_hash_of_its_post", t_posts_book_a_row_that_goes_changes_the_hash_of_its_post},
            {"a_row_with_too_many_pictures_shows_none", t_posts_book_a_row_with_too_many_pictures_shows_none})
