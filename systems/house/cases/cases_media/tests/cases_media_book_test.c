#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_media/tests/cases_media_kit.h"

static cases_media_state state;

static void store(uint32_t media, uint32_t owner, uint8_t parts, uint8_t seed) {
    media_kit_item item = {.media = media, .owner = owner, .owner_kind = CASES_OWNER_CASE, .parts = parts, .seed = seed};
    media_kit_store(&state, &item);
}

static void t_a_stored_item_is_found_with_its_parts(ctest_t *test) {
    const cases_media_item *found = NULL;
    const cases_media_part *parts = NULL;
    memset(&state, 0, sizeof state);
    store(70, 1, 2, 4);
    store(71, 2, 64, 5);
    found = cases_media_find(&state.book, 71);
    CHECK(test, found != NULL);
    if (found == NULL) return;
    CHECK_EQ_U64(test, found->owner, 2);
    CHECK_EQ_U64(test, found->editor, MEDIA_KIT_EDITOR);
    CHECK_EQ_I64(test, found->stored_us, MEDIA_KIT_TIME_US);
    CHECK_EQ_U64(test, found->parts, 64);
    parts = cases_media_parts(&state.book, found);
    CHECK(test, parts != NULL);
    if (parts == NULL) return;
    CHECK_EQ_U64(test, parts[0].hash[0], 5);
    CHECK_EQ_U64(test, parts[63].hash[31], 63);
    CHECK(test, cases_media_find(&state.book, 72) == NULL);
    CHECK(test, cases_media_find(&state.book, 0) == NULL);
}

static void t_a_file_is_used_until_every_item_with_it_is_erased(ctest_t *test) {
    memset(&state, 0, sizeof state);
    store(70, 1, 2, 4);
    store(71, 2, 1, 4);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_USED);
    CHECK_EQ_U64(test, media_kit_fate(&state, 9, 0), CASES_MEDIA_UNKNOWN);
    media_kit_erase(&state, CASES_TARGET_CASE, 1);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_USED);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 1), CASES_MEDIA_ERASED);
    media_kit_erase(&state, CASES_TARGET_CASE, 2);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_ERASED);
    store(72, 3, 1, 4);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_USED);
}

static void t_erasing_a_profile_or_a_like_numbered_article_keeps_it(ctest_t *test) {
    media_kit_item article = {.media = 71, .owner = 1, .owner_kind = CASES_OWNER_ARTICLE, .parts = 1, .seed = 5};
    memset(&state, 0, sizeof state);
    store(70, 1, 1, 4);
    media_kit_store(&state, &article);
    media_kit_erase(&state, CASES_TARGET_PROFILE, 1);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_USED);
    media_kit_erase(&state, CASES_TARGET_CASE, 1);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_ERASED);
    CHECK_EQ_U64(test, media_kit_fate(&state, 5, 0), CASES_MEDIA_USED);
}

static void t_a_second_item_with_a_number_is_dropped(ctest_t *test) {
    memset(&state, 0, sizeof state);
    store(70, 1, 1, 4);
    store(70, 2, 1, 5);
    store(0, 2, 1, 5);
    store(73, 2, 0, 5);
    store(73, 2, 65, 5);
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, state.book.dropped, 4);
    CHECK_EQ_U64(test, cases_media_find(&state.book, 70)->owner, 1);
    CHECK_EQ_U64(test, media_kit_fate(&state, 5, 0), CASES_MEDIA_UNKNOWN);
}

static void t_only_picture_and_video_types_are_kept(ctest_t *test) {
    media_kit_item item = {.media = 70, .owner = 1, .owner_kind = CASES_OWNER_CASE, .parts = 1, .seed = 4, .type = CASES_TYPE_QUICKTIME};
    memset(&state, 0, sizeof state);
    media_kit_store(&state, &item);
    CHECK_EQ_U64(test, state.book.count, 1);
    item.media = 71;
    item.type = UPLOAD_TYPE_MARKDOWN;
    media_kit_store(&state, &item);
    item.type = CASES_TYPE_QUICKTIME + 1;
    media_kit_store(&state, &item);
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, state.book.dropped, 2);
}

static void t_the_book_is_full_at_its_items_and_at_its_parts(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (uint32_t media = 1; media <= CASES_MEDIA_ITEMS; media++) store(media, 1, 1, 4);
    CHECK_EQ_U64(test, state.book.count, CASES_MEDIA_ITEMS);
    CHECK(test, !cases_media_room(&state.book, 1, 1));
    store(CASES_MEDIA_ITEMS + 1u, 1, 1, 4);
    CHECK_EQ_U64(test, state.book.dropped, 1);
    memset(&state, 0, sizeof state);
    for (uint32_t media = 1; media <= CASES_MEDIA_POOL_PARTS / 64u; media++) store(media, 1, 64, 4);
    CHECK_EQ_U64(test, state.book.parts, CASES_MEDIA_POOL_PARTS);
    CHECK(test, cases_media_room(&state.book, 1, 0));
    CHECK(test, !cases_media_room(&state.book, 1, 1));
    store(CASES_MEDIA_ITEMS, 1, 1, 4);
    CHECK_EQ_U64(test, state.book.dropped, 1);
}

static void t_broken_counts_read_nothing_outside_the_book(ctest_t *test) {
    cases_media_item item = {.first = CASES_MEDIA_POOL_PARTS, .parts = 1};
    memset(&state, 0xFF, sizeof state);
    CHECK(test, !cases_media_room(&state.book, 0, 0));
    CHECK(test, cases_media_find(&state.book, 5) == NULL);
    CHECK(test, cases_media_parts(&state.book, &item) == NULL);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_UNKNOWN);
}

static void store_article(uint32_t media, uint32_t article, uint8_t seed) {
    media_kit_item item = {.media = media, .owner = article, .owner_kind = CASES_OWNER_ARTICLE, .parts = 1, .seed = seed};
    media_kit_store(&state, &item);
}

static void t_a_removal_takes_one_file_of_that_article_only(ctest_t *test) {
    memset(&state, 0, sizeof state);
    store(70, 1, 1, 4);
    store_article(71, 1, 5);
    store_article(72, 1, 6);
    media_kit_remove(&state, 70, 1);
    media_kit_remove(&state, 71, 2);
    media_kit_remove(&state, 99, 1);
    for (uint8_t seed = 4; seed <= 6; seed++) CHECK_EQ_U64(test, media_kit_fate(&state, seed, 0), CASES_MEDIA_USED);
    media_kit_remove(&state, 71, 1);
    CHECK_EQ_U64(test, media_kit_fate(&state, 4, 0), CASES_MEDIA_USED);
    CHECK_EQ_U64(test, media_kit_fate(&state, 5, 0), CASES_MEDIA_ERASED);
    CHECK_EQ_U64(test, media_kit_fate(&state, 6, 0), CASES_MEDIA_USED);
}

static void open_article(uint32_t upload, uint32_t article) {
    cases_article_upload event = {.bytes = 5, .upload = upload, .article = article, .person = 1, .kind = CASES_UPLOAD_IMAGE, .parts = 1};
    media_kit_fold(&state, CASES_ARTICLE_UPLOAD, &event, sizeof event);
}

static bool article_room(uint32_t article, int64_t now_us) {
    return cases_media_article_room(&state.book, &state.desk, article, now_us);
}

static void t_open_uploads_count_until_they_end(ctest_t *test) {
    int64_t ended_us = MEDIA_KIT_TIME_US + (int64_t)CASES_MEDIA_UPLOAD_MS * 1000;
    memset(&state, 0, sizeof state);
    for (uint32_t index = 0; index < CASES_MEDIA_ARTICLE_FILES - 1u; index++) store_article(100 + index, 1, 4);
    CHECK(test, article_room(1, MEDIA_KIT_TIME_US));
    open_article(500, 1);
    CHECK_EQ_U64(test, state.desk.uploads[0].owner_kind, CASES_OWNER_ARTICLE);
    CHECK_EQ_U64(test, state.desk.uploads[0].scope, CASES_SCOPE_OWNERS);
    CHECK(test, !article_room(1, MEDIA_KIT_TIME_US));
    CHECK(test, article_room(2, MEDIA_KIT_TIME_US));
    CHECK(test, article_room(1, ended_us));
}

static void t_articles_take_at_most_1024_places_and_removed_ones_count(ctest_t *test) {
    memset(&state, 0, sizeof state);
    for (uint32_t index = 0; index < CASES_MEDIA_ARTICLES_FILES; index++) store(2000 + index, 7, 1, 4);
    CHECK(test, article_room(7, MEDIA_KIT_TIME_US));
    for (uint32_t index = 0; index < CASES_MEDIA_ARTICLES_FILES - 1u; index++) store_article(5000 + index, 10 + index, 5);
    CHECK(test, article_room(7, MEDIA_KIT_TIME_US));
    store_article(9000, 8, 5);
    CHECK(test, !article_room(7, MEDIA_KIT_TIME_US));
    media_kit_remove(&state, 9000, 8);
    CHECK(test, !article_room(7, MEDIA_KIT_TIME_US));
}

CTEST_SUITE("cases_media_book",
            {"a_removal_takes_one_file_of_that_article_only", t_a_removal_takes_one_file_of_that_article_only},
            {"open_uploads_count_until_they_end", t_open_uploads_count_until_they_end},
            {"articles_take_at_most_1024_places_and_removed_ones_count", t_articles_take_at_most_1024_places_and_removed_ones_count},
            {"a_stored_item_is_found_with_its_parts", t_a_stored_item_is_found_with_its_parts},
            {"a_file_is_used_until_every_item_with_it_is_erased", t_a_file_is_used_until_every_item_with_it_is_erased},
            {"erasing_a_profile_or_a_like_numbered_article_keeps_it", t_erasing_a_profile_or_a_like_numbered_article_keeps_it},
            {"a_second_item_with_a_number_is_dropped", t_a_second_item_with_a_number_is_dropped},
            {"only_picture_and_video_types_are_kept", t_only_picture_and_video_types_are_kept},
            {"the_book_is_full_at_its_items_and_at_its_parts", t_the_book_is_full_at_its_items_and_at_its_parts},
            {"broken_counts_read_nothing_outside_the_book", t_broken_counts_read_nothing_outside_the_book})
