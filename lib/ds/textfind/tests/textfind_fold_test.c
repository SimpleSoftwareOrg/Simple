#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/textfind/textfind.h"

enum { POOL_LIMIT = 4194304, SENTINEL = 0x5A, ROOM = 64 };

static char g_pool[POOL_LIMIT + 1];
static char g_out[POOL_LIMIT + 1];

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static bool folds_to(const char *literal, const char *expected) {
    char out[ROOM];
    uint32_t written = 0;
    memset(out, SENTINEL, sizeof out);
    if (!textfind_fold(text(literal), out, sizeof out, &written)) return false;
    return written == strlen(expected) && memcmp(out, expected, written) == 0 && out[written] == SENTINEL;
}

static bool refused(const char *literal) {
    char out[ROOM];
    uint32_t written = 77;
    memset(out, SENTINEL, sizeof out);
    if (textfind_fold(text(literal), out, sizeof out, &written)) return false;
    return written == 77 && out[0] == SENTINEL;
}

static void t_latin_capitals_fold_to_small_letters(ctest_t *test) {
    CHECK(test, folds_to("AZaz09-@[`{", "azaz09-@[`{"));
    CHECK(test, folds_to("Door Staff", "door staff"));
}

static void t_cyrillic_capitals_fold_to_small_letters(ctest_t *test) {
    CHECK(test, folds_to("\xD0\x90\xD0\x9F\xD0\xA0\xD0\xAF", "\xD0\xB0\xD0\xBF\xD1\x80\xD1\x8F"));
    CHECK(test, folds_to("\xD0\xB0\xD0\xBF\xD1\x80\xD1\x8F", "\xD0\xB0\xD0\xBF\xD1\x80\xD1\x8F"));
}

static void t_yo_and_the_extra_row_fold_like_pos(ctest_t *test) {
    CHECK(test, folds_to("\xD0\x81", "\xD1\x91"));
    CHECK(test, folds_to("\xD0\x80\xD0\x87\xD0\x8F", "\xD1\x90\xD1\x97\xD1\x9F"));
    CHECK(test, folds_to("\xD1\x91", "\xD1\x91"));
}

static void t_other_characters_stay_as_they_are(ctest_t *test) {
    CHECK(test, folds_to("\xC3\x89\xE2\x82\xAC\xF0\x9F\x98\x80\xD2\x90\xD1\xA0", "\xC3\x89\xE2\x82\xAC\xF0\x9F\x98\x80\xD2\x90\xD1\xA0"));
    CHECK(test, folds_to("\xE4\xB8\x90\xED\x9F\xBF", "\xE4\xB8\x90\xED\x9F\xBF"));
}

static void t_empty_text_folds_to_nothing(ctest_t *test) {
    char out[1] = {SENTINEL};
    uint32_t written = 77;
    CHECK(test, textfind_fold((core_str_t){NULL, 0}, out, 0, &written));
    CHECK_EQ_U64(test, written, 0);
    CHECK_EQ_U64(test, (unsigned char)out[0], SENTINEL);
}

static void t_invalid_utf8_is_refused_untouched(ctest_t *test) {
    CHECK(test, refused("\x80"));
    CHECK(test, refused("a\xD0"));
    CHECK(test, refused("\xC0\x80"));
    CHECK(test, refused("\xC1\xBF"));
    CHECK(test, refused("\xE0\x9F\xBF"));
    CHECK(test, refused("\xED\xA0\x80"));
    CHECK(test, refused("\xF4\x90\x80\x80"));
    CHECK(test, refused("\xF5\x80\x80\x80"));
}

static void t_bad_continuation_bytes_are_refused_untouched(ctest_t *test) {
    CHECK(test, refused("\xE2\x82"));
    CHECK(test, refused("\xD0\xD0"));
    CHECK(test, refused("\xC3\x7F"));
    CHECK(test, refused("\xC3\xC0"));
    CHECK(test, refused("\xE2\x82\x7F"));
    CHECK(test, refused("\xE2\x82\xC0"));
    CHECK(test, refused("\xF0\x8F\xBF\xBF"));
}

static void t_boundary_characters_are_valid(ctest_t *test) {
    CHECK(test, folds_to("\x7F\xC2\x80\xDF\xBF", "\x7F\xC2\x80\xDF\xBF"));
    CHECK(test, folds_to("\xE0\xA0\x80\xED\x9F\xBF\xEE\x80\x80\xEF\xBF\xBF", "\xE0\xA0\x80\xED\x9F\xBF\xEE\x80\x80\xEF\xBF\xBF"));
    CHECK(test, folds_to("\xF0\x90\x80\x80\xF4\x8F\xBF\xBF", "\xF0\x90\x80\x80\xF4\x8F\xBF\xBF"));
}

static void t_missing_pointers_are_refused(ctest_t *test) {
    char out[4];
    uint32_t written = 0;
    CHECK(test, !textfind_fold(text("ab"), NULL, sizeof out, &written));
    CHECK(test, !textfind_fold(text("ab"), out, sizeof out, NULL));
    CHECK(test, !textfind_fold((core_str_t){NULL, 2}, out, sizeof out, &written));
}

static void t_room_must_hold_the_text(ctest_t *test) {
    char out[4];
    uint32_t written = 0;
    CHECK(test, !textfind_fold(text("\xD0\x90\xD0\x91"), out, 3, &written));
    CHECK(test, textfind_fold(text("\xD0\x90\xD0\x91"), out, 4, &written));
    CHECK_EQ_U64(test, written, 4);
    CHECK_EQ_MEM(test, out, 4, "\xD0\xB0\xD0\xB1", 4);
}

static void t_the_pool_limit_is_four_mebibytes(ctest_t *test) {
    uint32_t written = 0;
    memset(g_pool, 'Q', sizeof g_pool);
    CHECK(test, textfind_fold((core_str_t){g_pool, POOL_LIMIT}, g_out, sizeof g_out, &written));
    CHECK_EQ_U64(test, written, 4194304);
    CHECK_EQ_U64(test, (unsigned char)g_out[POOL_LIMIT - 1], 'q');
    CHECK(test, !textfind_fold((core_str_t){g_pool, POOL_LIMIT + 1}, g_out, sizeof g_out, &written));
    CHECK_EQ_U64(test, TEXTFIND_POOL_MAX, 4194304);
}

CTEST_SUITE("textfind_fold",
    {"latin_capitals_fold_to_small_letters", t_latin_capitals_fold_to_small_letters},
    {"cyrillic_capitals_fold_to_small_letters", t_cyrillic_capitals_fold_to_small_letters},
    {"yo_and_the_extra_row_fold_like_pos", t_yo_and_the_extra_row_fold_like_pos},
    {"other_characters_stay_as_they_are", t_other_characters_stay_as_they_are},
    {"empty_text_folds_to_nothing", t_empty_text_folds_to_nothing},
    {"invalid_utf8_is_refused_untouched", t_invalid_utf8_is_refused_untouched},
    {"bad_continuation_bytes_are_refused_untouched", t_bad_continuation_bytes_are_refused_untouched},
    {"boundary_characters_are_valid", t_boundary_characters_are_valid},
    {"missing_pointers_are_refused", t_missing_pointers_are_refused},
    {"room_must_hold_the_text", t_room_must_hold_the_text},
    {"the_pool_limit_is_four_mebibytes", t_the_pool_limit_is_four_mebibytes})
