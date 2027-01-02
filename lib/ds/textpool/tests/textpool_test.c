#include "lib/ds/textpool/textpool.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { BYTES = 64, ROWS = 6, LONGEST = 48, TEN = 10 };

typedef struct state {
    textpool pool;
    uint8_t bytes[BYTES];
    textpool_row rows[ROWS];
} state;

static state g_now;
static state g_before;
static uint8_t g_letters[BYTES];
static uint8_t g_digest[TEXTPOOL_DIGEST_BYTES];

static void begin(uint32_t row_count) {
    memset(&g_now, 0, sizeof g_now);
    textpool_init(&g_now.pool, &(textpool_memory){g_now.bytes, g_now.rows, BYTES, row_count, LONGEST});
}

static textpool_text text_of(char letter, uint32_t count) {
    memset(g_letters, letter, sizeof g_letters);
    (void)sha256_of(g_letters, count, g_digest);
    return (textpool_text){g_letters, count};
}

static textpool_rc put(char letter, uint32_t count) {
    textpool_text text = text_of(letter, count);
    return textpool_put(&g_now.pool, g_digest, text);
}

static bool use(char letter, uint32_t count) {
    (void)text_of(letter, count);
    return textpool_use(&g_now.pool, g_digest);
}

static bool drop(char letter, uint32_t count) {
    (void)text_of(letter, count);
    return textpool_drop(&g_now.pool, g_digest);
}

static const uint8_t *place_of(char letter, uint32_t count) {
    textpool_text wanted = text_of(letter, count);
    textpool_text view = {0};
    if (!textpool_get(&g_now.pool, g_digest, &view)) return NULL;
    return view.count == count && memcmp(view.bytes, wanted.bytes, count) == 0 ? view.bytes : NULL;
}

static bool has(char letter) {
    return place_of(letter, TEN) != NULL;
}

static void put_letters(ctest_t *test, const char *letters) {
    for (const char *letter = letters; *letter != '\0'; letter++) CHECK_EQ_U64(test, put(*letter, TEN), TEXTPOOL_STORED);
}

static void drop_letters(ctest_t *test, const char *letters) {
    for (const char *letter = letters; *letter != '\0'; letter++) CHECK(test, drop(*letter, TEN));
}

static void only_these_are_there(ctest_t *test, const char *letters) {
    for (char letter = 'a'; letter <= 'g'; letter++) CHECK(test, has(letter) == (strchr(letters, letter) != NULL));
}

static void remember(void) {
    g_before = g_now;
}

static void nothing_changed(ctest_t *test) {
    ctest_raw(&g_now, sizeof g_now);
    ctest_raw(&g_before, sizeof g_before);
    CHECK_EQ_MEM(test, &g_now, sizeof g_now, &g_before, sizeof g_before);
}

static void t_the_same_text_is_stored_once(ctest_t *test) {
    const uint8_t *place;
    begin(ROWS);
    CHECK_EQ_U64(test, put('a', LONGEST), TEXTPOOL_STORED);
    place = place_of('a', LONGEST);
    CHECK(test, place != NULL);
    CHECK_EQ_U64(test, put('a', LONGEST), TEXTPOOL_SHARED);
    CHECK(test, place_of('a', LONGEST) == place);
    CHECK_EQ_U64(test, g_now.pool.stored_bytes, LONGEST);
    CHECK(test, drop('a', LONGEST));
    CHECK_EQ_U64(test, put('b', LONGEST), TEXTPOOL_FULL);
    CHECK(test, drop('a', LONGEST));
    CHECK(test, !drop('a', LONGEST));
    CHECK_EQ_U64(test, put('b', LONGEST), TEXTPOOL_STORED);
}

static void t_a_wrong_digest_is_refused(ctest_t *test) {
    begin(ROWS);
    put_letters(test, "a");
    remember();
    (void)text_of('a', TEN);
    memset(g_letters, 'b', sizeof g_letters);
    CHECK_EQ_U64(test, textpool_put(&g_now.pool, g_digest, (textpool_text){g_letters, TEN}), TEXTPOOL_WRONG_DIGEST);
    (void)text_of('c', TEN);
    g_digest[TEXTPOOL_DIGEST_BYTES - 1] ^= 1u;
    CHECK_EQ_U64(test, textpool_put(&g_now.pool, g_digest, (textpool_text){g_letters, TEN}), TEXTPOOL_WRONG_DIGEST);
    nothing_changed(test);
}

static void t_a_full_pool_changes_nothing(ctest_t *test) {
    begin(ROWS);
    put_letters(test, "abcdef");
    drop_letters(test, "b");
    remember();
    CHECK_EQ_U64(test, put('g', 15), TEXTPOOL_FULL);
    nothing_changed(test);
    CHECK_EQ_U64(test, put('g', 14), TEXTPOOL_STORED);
    remember();
    CHECK_EQ_U64(test, put('h', 0), TEXTPOOL_FULL);
    CHECK_EQ_U64(test, put('i', 1), TEXTPOOL_FULL);
    nothing_changed(test);
}

static void t_a_pool_without_rows_is_full(ctest_t *test) {
    begin(0);
    CHECK_EQ_U64(test, put('a', TEN), TEXTPOOL_FULL);
    CHECK(test, !use('a', TEN) && !drop('a', TEN) && !has('a'));
}

static void t_the_limit_of_one_text(ctest_t *test) {
    begin(ROWS);
    remember();
    CHECK_EQ_U64(test, put('a', LONGEST + 1), TEXTPOOL_TOO_LONG);
    nothing_changed(test);
    CHECK_EQ_U64(test, put('a', LONGEST), TEXTPOOL_STORED);
}

static void t_an_empty_text_is_a_text(ctest_t *test) {
    textpool_text view = {0};
    begin(ROWS);
    (void)text_of('a', 0);
    CHECK_EQ_U64(test, textpool_put(&g_now.pool, g_digest, (textpool_text){NULL, 0}), TEXTPOOL_STORED);
    CHECK(test, textpool_get(&g_now.pool, g_digest, &view));
    CHECK(test, view.bytes != NULL && view.count == 0);
    CHECK_EQ_U64(test, put('b', 0), TEXTPOOL_SHARED);
}

static void t_the_one_longest_unused_goes_first(ctest_t *test) {
    begin(4);
    put_letters(test, "abcd");
    drop_letters(test, "cabd");
    CHECK(test, use('c', TEN));
    drop_letters(test, "c");
    put_letters(test, "e");
    only_these_are_there(test, "bcde");
    put_letters(test, "f");
    only_these_are_there(test, "cdef");
    put_letters(test, "g");
    only_these_are_there(test, "cefg");
}

static void t_looking_at_a_text_is_no_use(ctest_t *test) {
    begin(2);
    put_letters(test, "ab");
    drop_letters(test, "ab");
    CHECK(test, has('a'));
    put_letters(test, "c");
    CHECK(test, !has('a') && has('b'));
}

static void t_nothing_goes_while_the_end_has_room(ctest_t *test) {
    begin(ROWS);
    put_letters(test, "abcde");
    drop_letters(test, "abcde");
    CHECK_EQ_U64(test, put('f', BYTES - 5 * TEN), TEXTPOOL_STORED);
    CHECK(test, has('a') && has('b') && has('c') && has('d') && has('e'));
}

static void t_an_eighth_becomes_free_at_once(ctest_t *test) {
    begin(ROWS);
    put_letters(test, "abcd");
    CHECK_EQ_U64(test, put('f', BYTES - 4 * TEN), TEXTPOOL_STORED);
    drop_letters(test, "abcd");
    CHECK_EQ_U64(test, put('g', 2), TEXTPOOL_STORED);
    CHECK(test, !has('a') && has('b') && has('c') && has('d'));
    CHECK_EQ_U64(test, BYTES - g_now.pool.end, BYTES / 8);
    CHECK_EQ_U64(test, put('h', BYTES / 8), TEXTPOOL_STORED);
    CHECK(test, has('b') && place_of('g', 2) != NULL);
}

static void t_an_eighth_is_free_beside_the_new_text(ctest_t *test) {
    begin(ROWS);
    put_letters(test, "abcd");
    CHECK_EQ_U64(test, put('f', BYTES - 4 * TEN), TEXTPOOL_STORED);
    drop_letters(test, "abcd");
    CHECK_EQ_U64(test, put('g', 3), TEXTPOOL_STORED);
    CHECK(test, !has('a') && !has('b') && has('c') && has('d'));
}

static void t_a_view_stays_through_use_and_drop(ctest_t *test) {
    const uint8_t *place;
    begin(ROWS);
    put_letters(test, "ab");
    place = place_of('b', TEN);
    drop_letters(test, "ab");
    CHECK(test, use('b', TEN));
    CHECK(test, place != NULL && place_of('b', TEN) == place);
}

static void t_a_text_that_is_not_there(ctest_t *test) {
    begin(ROWS);
    put_letters(test, "a");
    remember();
    CHECK(test, !use('b', TEN) && !drop('b', TEN) && !has('b'));
    nothing_changed(test);
}

static void t_the_count_of_uses_does_not_wrap(ctest_t *test) {
    begin(1);
    put_letters(test, "a");
    g_now.rows[0].uses = UINT32_MAX;
    remember();
    CHECK(test, !use('a', TEN));
    CHECK_EQ_U64(test, put('a', TEN), TEXTPOOL_FULL);
    nothing_changed(test);
}

CTEST_SUITE("textpool", {"the_same_text_is_stored_once", t_the_same_text_is_stored_once},
            {"a_wrong_digest_is_refused", t_a_wrong_digest_is_refused},
            {"a_full_pool_changes_nothing", t_a_full_pool_changes_nothing},
            {"a_pool_without_rows_is_full", t_a_pool_without_rows_is_full}, {"the_limit_of_one_text", t_the_limit_of_one_text},
            {"an_empty_text_is_a_text", t_an_empty_text_is_a_text},
            {"the_one_longest_unused_goes_first", t_the_one_longest_unused_goes_first},
            {"looking_at_a_text_is_no_use", t_looking_at_a_text_is_no_use},
            {"nothing_goes_while_the_end_has_room", t_nothing_goes_while_the_end_has_room},
            {"an_eighth_becomes_free_at_once", t_an_eighth_becomes_free_at_once},
            {"an_eighth_is_free_beside_the_new_text", t_an_eighth_is_free_beside_the_new_text},
            {"a_view_stays_through_use_and_drop", t_a_view_stays_through_use_and_drop},
            {"a_text_that_is_not_there", t_a_text_that_is_not_there},
            {"the_count_of_uses_does_not_wrap", t_the_count_of_uses_does_not_wrap})
