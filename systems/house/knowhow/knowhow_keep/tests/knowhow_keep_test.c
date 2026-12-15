#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"

enum { ARTICLE = 4242, OTHER = 77, EDITOR = 9 };

static knowhow_keep_state state;
static char big[KNOWHOW_TEXT_MAX + 1];

static void reset(void) {
    memset(&state, 0, sizeof state);
    knowhow_kit_at(knowhow_kit_time_us);
}

static knowhow_kit_article spec(uint32_t article, uint32_t version, const char *title, const char *body) {
    knowhow_kit_article made = {.article = article, .version = version, .editor = EDITOR, .category = 3,
                                .access = KNOWHOW_ACCESS_STAFF, .texts = {title, body, "Open\nClose", "bar,door"}};
    return made;
}

static void set(uint32_t article, uint32_t version, const char *title, const char *body) {
    knowhow_kit_article made = spec(article, version, title, body);
    knowhow_kit_set(&state, &made);
}

static bool current_is(uint32_t article, const char *title, const char *body) {
    knowhow_keep_parts parts;
    const knowhow_keep_article *found = knowhow_keep_find(&state.book, article);
    if (!knowhow_keep_text_of(&state.text, article, knowhow_keep_latest(found), &parts)) return false;
    if (parts.parts[0].len != strlen(title) || memcmp(parts.parts[0].ptr, title, strlen(title)) != 0) return false;
    return parts.parts[1].len == strlen(body) && memcmp(parts.parts[1].ptr, body, strlen(body)) == 0;
}

static void t_the_sizes_and_limits_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(knowhow_keep_version), 80);
    CHECK_EQ_U64(test, sizeof(knowhow_keep_marks), 152);
    CHECK_EQ_U64(test, sizeof(knowhow_keep_article), 2744);
    CHECK_EQ_U64(test, sizeof(knowhow_book), 1404952);
    CHECK_EQ_U64(test, sizeof(knowhow_text_entry), 24);
    CHECK_EQ_U64(test, sizeof(knowhow_text), 2109456);
    CHECK_EQ_U64(test, sizeof(knowhow_receipts), 8464);
    CHECK_EQ_U64(test, KNOWHOW_KEEP_LINKS, 16);
    CHECK_EQ_U64(test, KNOWHOW_KEEP_READERS, 64);
    CHECK_EQ_U64(test, KNOWHOW_KEEP_ARTICLES, 512);
    CHECK_EQ_U64(test, KNOWHOW_KEEP_VERSIONS, 32);
    CHECK_EQ_U64(test, KNOWHOW_KEEP_POOL_BYTES, 2097152);
}

static void t_a_first_version_opens_the_article_and_its_text(ctest_t *test) {
    const knowhow_keep_article *article;
    reset();
    knowhow_kit_started(&state, 3);
    set(ARTICLE, 1, "Closing the bar", "Count the till.");
    article = knowhow_keep_find(&state.book, ARTICLE);
    CHECK(test, article != NULL);
    CHECK_EQ_U64(test, state.book.count, 1);
    CHECK_EQ_U64(test, article->latest, 1);
    CHECK_EQ_U64(test, article->creator, EDITOR);
    CHECK_EQ_U64(test, article->category, 3);
    CHECK_EQ_U64(test, article->kept, 1);
    CHECK_EQ_U64(test, article->versions[0].starts, 3);
    CHECK_EQ_U64(test, article->versions[0].sizes[0], 15);
    CHECK_EQ_U64(test, article->versions[0].stored, KNOWHOW_KEEP_WAITING);
    CHECK_EQ_I64(test, article->created_us, knowhow_kit_time_us);
    CHECK_EQ_U64(test, state.text.used, 15 + 15 + 10 + 8 + 3);
    CHECK(test, memcmp(state.text.pool, "Closing the bar\nCount the till.\nOpen\nClose\nbar,door", 51) == 0);
    CHECK(test, current_is(ARTICLE, "Closing the bar", "Count the till."));
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_a_new_version_replaces_the_text_and_moves_the_others(ctest_t *test) {
    reset();
    set(ARTICLE, 1, "First", "one");
    set(OTHER, 1, "Second", "two");
    set(ARTICLE, 2, "First again", "one, longer");
    CHECK_EQ_U64(test, state.text.entries[1].start, 0);
    CHECK_EQ_U64(test, state.text.entries[0].start, state.text.entries[1].bytes);
    CHECK(test, current_is(ARTICLE, "First again", "one, longer"));
    CHECK(test, current_is(OTHER, "Second", "two"));
    CHECK_EQ_U64(test, knowhow_keep_find(&state.book, ARTICLE)->kept, 2);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_an_old_or_repeated_version_is_not_applied(ctest_t *test) {
    reset();
    set(ARTICLE, 4, "Four", "four");
    set(ARTICLE, 4, "Four again", "x");
    set(ARTICLE, 3, "Three", "x");
    CHECK_EQ_U64(test, state.book.unapplied, 2);
    CHECK_EQ_U64(test, state.text.dropped, 2);
    CHECK(test, current_is(ARTICLE, "Four", "four"));
    set(ARTICLE, 5, "Five", "five");
    CHECK(test, current_is(ARTICLE, "Five", "five"));
}

static void t_thirty_two_versions_are_kept_and_the_oldest_goes(ctest_t *test) {
    const knowhow_keep_article *article;
    reset();
    for (uint32_t version = 1; version <= 33; version++) set(ARTICLE, version, "Title", "body");
    article = knowhow_keep_find(&state.book, ARTICLE);
    CHECK_EQ_U64(test, article->kept, 32);
    CHECK_EQ_U64(test, article->versions[0].number, 2);
    CHECK_EQ_U64(test, article->versions[31].number, 33);
    CHECK(test, knowhow_keep_version_of(article, 1) == NULL);
    CHECK(test, knowhow_keep_version_of(article, 2) != NULL);
}

static void t_five_hundred_twelve_articles_fit_and_one_more_is_not_applied(ctest_t *test) {
    reset();
    for (uint32_t article = 1; article <= 513; article++) set(article, 1, "T", "");
    CHECK_EQ_U64(test, state.book.count, 512);
    CHECK_EQ_U64(test, state.text.count, 512);
    CHECK(test, knowhow_keep_find(&state.book, 512) != NULL);
    CHECK(test, knowhow_keep_find(&state.book, 513) == NULL);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_a_text_past_the_two_mebibyte_pool_is_dropped(ctest_t *test) {
    knowhow_keep_parts parts;
    const knowhow_keep_article *article;
    reset();
    memset(big, 'b', KNOWHOW_TEXT_MAX - 19u);
    big[KNOWHOW_TEXT_MAX - 19u] = 0;
    for (uint32_t index = 1; index <= 34; index++) set(index, 1, "T", big);
    CHECK_EQ_U64(test, state.text.used, 34u * 60003u);
    CHECK_EQ_U64(test, knowhow_keep_room(&state.text, 99), 2097152u - 34u * 60003u);
    CHECK_EQ_U64(test, knowhow_keep_room(&state.text, 1), 2097152u - 33u * 60003u);
    set(35, 1, "T", big);
    article = knowhow_keep_find(&state.book, 35);
    CHECK(test, article != NULL);
    CHECK(test, !knowhow_keep_text_of(&state.text, 35, knowhow_keep_latest(article), &parts));
    CHECK_EQ_U64(test, state.text.dropped, 1);
    CHECK(test, knowhow_kit_sound(&state));
}

static void t_a_stored_body_with_its_length_records_the_hash_once(ctest_t *test) {
    const knowhow_keep_version *version;
    uint8_t hash[KNOWHOW_HASH_BYTES];
    reset();
    set(ARTICLE, 1, "Title", "body");
    knowhow_kit_stored(&state, ARTICLE, 1, 5 + 4 + 10 + 8 + 1);
    knowhow_kit_stored(&state, ARTICLE, 1, 5 + 4 + 10 + 8);
    version = knowhow_keep_version_of(knowhow_keep_find(&state.book, ARTICLE), 1);
    CHECK_EQ_U64(test, version->stored, KNOWHOW_KEEP_STORED);
    knowhow_kit_hash(ARTICLE, 1, hash);
    CHECK(test, memcmp(version->hash, hash, sizeof hash) == 0);
    knowhow_kit_stored(&state, ARTICLE, 1, 5 + 4 + 10 + 8);
    knowhow_kit_stored(&state, ARTICLE, 2, 5 + 4 + 10 + 8);
    CHECK_EQ_U64(test, state.book.unapplied, 3);
}

static void t_a_malformed_version_is_not_applied(ctest_t *test) {
    knowhow_kit_article made;
    reset();
    made = spec(ARTICLE, 1, "", "x");
    knowhow_kit_set(&state, &made);
    made = spec(0, 1, "T", "x");
    knowhow_kit_set(&state, &made);
    made = spec(ARTICLE, 0, "T", "x");
    knowhow_kit_set(&state, &made);
    made = spec(ARTICLE, 1, "T", "x");
    made.access = 3;
    knowhow_kit_set(&state, &made);
    made.access = KNOWHOW_ACCESS_OWNERS;
    made.flags = 2;
    knowhow_kit_set(&state, &made);
    made.flags = 1;
    made.category = 256;
    knowhow_kit_set(&state, &made);
    made.category = 255;
    made.editor = 0;
    knowhow_kit_set(&state, &made);
    CHECK_EQ_U64(test, state.book.count, 0);
    CHECK_EQ_U64(test, state.book.unapplied, 7);
    CHECK_EQ_U64(test, state.text.dropped, 7);
}

static void t_the_parts_are_bounded_and_together_at_most_sixty_thousand(ctest_t *test) {
    knowhow_article_set event = {.article = 1, .version = 1, .editor = 1, .access = 1, .title_bytes = 160, .body_bytes = 43328,
                                 .steps_bytes = 16000, .tags_bytes = 512};
    CHECK(test, knowhow_keep_accepts(&event, 60000));
    CHECK(test, !knowhow_keep_accepts(&event, 59999));
    event.body_bytes = 43329;
    CHECK(test, !knowhow_keep_accepts(&event, 60001));
    event = (knowhow_article_set){.article = 1, .version = 1, .editor = 1, .access = 1, .title_bytes = 161};
    CHECK(test, !knowhow_keep_accepts(&event, 161));
    event = (knowhow_article_set){.article = 1, .version = 1, .editor = 1, .access = 1, .title_bytes = 1, .steps_bytes = 16001};
    CHECK(test, !knowhow_keep_accepts(&event, 16002));
    event = (knowhow_article_set){.article = 1, .version = 1, .editor = 1, .access = 1, .title_bytes = 1, .tags_bytes = 513};
    CHECK(test, !knowhow_keep_accepts(&event, 514));
    event.tags_bytes = 512;
    CHECK(test, knowhow_keep_accepts(&event, 513));
}

static void t_new_ids_are_not_zero_and_not_taken(ctest_t *test) {
    uint32_t first;
    reset();
    first = knowhow_keep_new_id(&state.book, 7);
    CHECK(test, first != 0u);
    CHECK_EQ_U64(test, knowhow_keep_new_id(&state.book, 7), first);
    CHECK(test, knowhow_keep_new_id(&state.book, 8) != first);
    set(first, 1, "Taken", "");
    CHECK(test, knowhow_keep_new_id(&state.book, 7) != first);
    CHECK(test, knowhow_keep_new_id(&state.book, 7) != 0u);
    CHECK_EQ_U64(test, knowhow_keep_mix(0), 0xe220a8397b1dcdafu);
}

CTEST_SUITE("knowhow_keep", {"the_sizes_and_limits_are_pinned", t_the_sizes_and_limits_are_pinned},
            {"a_first_version_opens_the_article_and_its_text", t_a_first_version_opens_the_article_and_its_text},
            {"a_new_version_replaces_the_text_and_moves_the_others", t_a_new_version_replaces_the_text_and_moves_the_others},
            {"an_old_or_repeated_version_is_not_applied", t_an_old_or_repeated_version_is_not_applied},
            {"thirty_two_versions_are_kept_and_the_oldest_goes", t_thirty_two_versions_are_kept_and_the_oldest_goes},
            {"five_hundred_twelve_articles_fit_and_one_more_is_not_applied",
             t_five_hundred_twelve_articles_fit_and_one_more_is_not_applied},
            {"a_text_past_the_two_mebibyte_pool_is_dropped", t_a_text_past_the_two_mebibyte_pool_is_dropped},
            {"a_stored_body_with_its_length_records_the_hash_once", t_a_stored_body_with_its_length_records_the_hash_once},
            {"a_malformed_version_is_not_applied", t_a_malformed_version_is_not_applied},
            {"the_parts_are_bounded_and_together_at_most_sixty_thousand",
             t_the_parts_are_bounded_and_together_at_most_sixty_thousand},
            {"new_ids_are_not_zero_and_not_taken", t_new_ids_are_not_zero_and_not_taken})
