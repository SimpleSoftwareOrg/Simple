#include "ctest/ctest.h"
#include "lib/fmt/deskplan/names/desknames.h"

static void desknames_expect_valid(ctest_t *test, const char *name) {
    size_t bad_at = 99;
    CHECK(test, desknames_valid(core_str_from_cstr(name), &bad_at));
}

static void desknames_expect_bad(ctest_t *test, const char *name, size_t want) {
    size_t bad_at = 99;
    CHECK(test, !desknames_valid(core_str_from_cstr(name), &bad_at));
    CHECK_EQ_U64(test, bad_at, want);
}

static void desknames_expect_same(ctest_t *test, const char *left, const char *right, bool want) {
    CHECK_EQ_U64(test, desknames_same(core_str_from_cstr(left), core_str_from_cstr(right)), want);
    CHECK_EQ_U64(test, desknames_same(core_str_from_cstr(right), core_str_from_cstr(left)), want);
}

static void desknames_test_plain_names_valid(ctest_t *test) {
    desknames_expect_valid(test, "Pay now");
    desknames_expect_valid(test, "7");
    desknames_expect_valid(test, "\xD0\x9F\xD1\x83\xD0\xB1\xD0\xBB\xD0\xB8\xD0\xBA\xD1\x83\xD0\xB2\xD0\xB0\xD0\xB9");
    desknames_expect_valid(test, "\xE2\x82\xAC 5");
    desknames_expect_valid(test, "\xE2\x84\x96 5");
    desknames_expect_valid(test, "\xF0\x9F\x8E\x89 Party");
    size_t bad_at = 99;
    CHECK(test, !desknames_valid((core_str_t){"", 0}, &bad_at));
    CHECK(test, !desknames_valid((core_str_t){"A\0B", 3}, &bad_at));
    CHECK_EQ_U64(test, bad_at, 1);
}

static void desknames_test_spaces(ctest_t *test) {
    desknames_expect_bad(test, " Pay", 0);
    desknames_expect_bad(test, "Pay ", 3);
    desknames_expect_bad(test, "Pay  now", 4);
    desknames_expect_bad(test, " ", 0);
    desknames_expect_bad(test, "Pay\xC2\xA0now", 3);
    desknames_expect_bad(test, "Pay\tnow", 3);
}

static void desknames_test_ranges_refused(ctest_t *test) {
    static const char *const names[36] = {
        "A\x1F", "A\"", "A\x7F", "A\xC2\x80", "A\xC2\xA0", "A\xC9\x91", "A\xC9\xA1", "A\xCC\x80", "A\xCD\xAF",
        "A\xE1\x85\x9F", "A\xE1\x85\xA0", "A\xE1\x9A\x80", "A\xE1\x9E\xB4", "A\xE1\x9E\xB5", "A\xE1\xAA\xB0", "A\xE1\xAB\xBF",
        "A\xE1\xB7\x80", "A\xE1\xB7\xBF", "A\xE2\x80\x80", "A\xE2\x80\xAF", "A\xE2\x81\x9F", "A\xE2\x83\x90", "A\xE2\x83\xBF",
        "A\xE2\x92\xB6", "A\xE2\x93\xA9", "A\xE3\x80\x80", "A\xE3\x85\xA4", "A\xEF\xAC\x80", "A\xEF\xAC\x86", "A\xEF\xB8\x8F",
        "A\xEF\xB8\xA0", "A\xEF\xBC\xB0", "A\xEF\xBD\x81", "A\xEF\xBE\xA0", "A\xF0\x9D\x90\x8F", "A\xF3\xA0\x84\x80",
    };
    for (size_t idx = 0; idx < 36u; idx++) {
        desknames_expect_bad(test, names[idx], 1);
    }
}

static void desknames_test_hidden_and_broken_refused(ctest_t *test) {
    desknames_expect_bad(test, "Pa\xC2\xADy", 2);
    desknames_expect_bad(test, "Pa\xE2\x80\x8By", 2);
    desknames_expect_bad(test, "Pa\xE2\x80\xAEy", 2);
    desknames_expect_bad(test, "Pa\xFFy", 2);
    desknames_expect_bad(test, "Pa\xC0\xAFy", 2);
    desknames_expect_bad(test, "Pa\xD0", 2);
}

static void desknames_test_two_alphabets_in_one_word(ctest_t *test) {
    desknames_expect_bad(test, "\xD0\xA0ublish", 2);
    desknames_expect_bad(test, "\xCE\xA1" "ay", 2);
    desknames_expect_bad(test, "Pay\xD0\xB3 now", 3);
    desknames_expect_bad(test, "Go \xD6\x85k", 5);
    desknames_expect_bad(test, "\xE1\x8E\xAAgo", 3);
    desknames_expect_bad(test, "A\xEA\xAD\xB0", 1);
    desknames_expect_bad(test, "\xE1\xB8\x80\xD0\xB0", 3);
    desknames_expect_bad(test, "\xC3\x80\xD0\xB0", 2);
    desknames_expect_bad(test, "\xC3\xA0\xD0\xB0", 2);
    desknames_expect_bad(test, "\xC3\xBC\xD0\xB0", 2);
    desknames_expect_bad(test, "\xC4\xB1\xD0\xB0", 2);
    desknames_expect_bad(test, "\xE1\xBC\x80\xD0\xB0", 3);
    desknames_expect_valid(test, "PDF-\xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB");
    desknames_expect_valid(test, "PDF \xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB");
    desknames_expect_valid(test, "\xCE\xA0\xCE\xBB\xCE\xB7");
}

static void desknames_test_case_folds(ctest_t *test) {
    static const char *const pairs[24][2] = {
        {"A", "a"}, {"Z", "z"}, {"\xC3\x80", "\xC3\xA0"}, {"\xC3\x9E", "\xC3\xBE"}, {"\xC4\x80", "\xC4\x81"},
        {"\xC4\xB6", "\xC4\xB7"}, {"\xC5\x81", "\xC5\x82"}, {"\xC5\xA0", "\xC5\xA1"}, {"\xC5\xBB", "\xC5\xBC"},
        {"\xC7\x8D", "\xC7\x8E"}, {"\xC7\xA6", "\xC7\xA7"}, {"\xC8\x98", "\xC8\x99"}, {"\xC8\xB2", "\xC8\xB3"},
        {"\xD0\x81", "\xD1\x91"}, {"\xD0\x96", "\xD0\xB6"}, {"\xD1\xA0", "\xD1\xA1"}, {"\xD2\x90", "\xD2\x91"},
        {"\xD3\x81", "\xD3\x82"}, {"\xD3\x90", "\xD3\x91"}, {"\xE1\xB9\xA0", "\xE1\xB9\xA1"}, {"\xE1\xBB\x84", "\xE1\xBB\x85"},
        {"\xC5\xB8", "\xC3\xBF"}, {"\xC6\x8F", "\xC9\x99"}, {"\xE1\xBA\x9E", "\xC3\x9F"},
    };
    for (size_t idx = 0; idx < 24u; idx++) {
        desknames_expect_same(test, pairs[idx][0], pairs[idx][1], true);
    }
    desknames_expect_same(test, "\xC3\x97", "\xC3\xB7", false);
    desknames_expect_same(test, "\xC4\x81", "\xC4\x82", false);
}

static void desknames_test_twins_fold(ctest_t *test) {
    desknames_expect_same(test, "PAY", "\xD0\xA0\xD0\x90\xD0\xA3", true);
    desknames_expect_same(test, "\xC4\xB0", "i", true);
    desknames_expect_same(test, "\xC4\xB1", "i", true);
    desknames_expect_same(test, "Don't", "don\xE2\x80\x99t", true);
    desknames_expect_same(test, "Don't", "don\xE2\x80\x98t", true);
    desknames_expect_same(test, "Don't", "don\xCA\xBCt", true);
    desknames_expect_same(test, "Pay-now", "pay\xE2\x80\x90now", true);
    desknames_expect_same(test, "Pay-now", "pay\xE2\x80\x91now", true);
    desknames_expect_same(test, "Pay-now", "pay\xE2\x80\x92now", true);
    desknames_expect_same(test, "Pay-now", "pay\xE2\x80\x93now", true);
    desknames_expect_same(test, "Pay-now", "pay\xE2\x80\x94now", true);
    desknames_expect_same(test, "Pay-now", "pay\xE2\x88\x92now", true);
    desknames_expect_same(test, "Pay  now", "pay now", true);
}

static void desknames_test_page_letters_fold(ctest_t *test) {
    static const char *const same[25] = {
        "Pay\tnow", "Pay\r\nnow", "Pay\xC2\xA0now", "Pay\xE1\x9A\x80now", "Pay\xE2\x80\x80now", "Pay\xE2\x80\x8Anow",
        "Pay\xE2\x80\xAFnow", "Pay\xE2\x81\x9Fnow", "Pay\xE3\x80\x80now", " Pay now", "Pay now \xC2\xA0", "Pay \xC2\xA0 now",
        "P\x01" "ay now", "P\x0E" "ay now", "P\x7F" "ay now", "P\xC2\xAD" "ay now", "P\xE2\x80\x8B" "ay now", "P\xCD\x8F" "ay now",
        "P\xE1\x85\x9F" "ay now", "P\xE1\x9E\xB4" "ay now", "P\xE1\xA0\x8B" "ay now", "P\xE3\x85\xA4" "ay now",
        "P\xEF\xB8\x8F" "ay now", "P\xEF\xBE\xA0" "ay now", "Pay \xF3\xA0\x84\x80 now",
    };
    for (size_t idx = 0; idx < 25u; idx++) {
        desknames_expect_same(test, "Pay now", same[idx], true);
    }
    desknames_expect_same(test, "Pay now", "P\xCC\x81" "ay now", false);
    desknames_expect_same(test, "Don't", "don\xE2\x80\x9Bt", true);
    desknames_expect_same(test, "Don't", "don\xE2\x80\xB2t", true);
    desknames_expect_same(test, "Don't", "don\xEF\xBC\x87t", true);
    desknames_expect_same(test, "Don't", "don`t", true);
    desknames_expect_same(test, "Don't", "don\xC2\xB4t", true);
}

static void desknames_test_reader_gives_letters(ctest_t *test) {
    desknames_reader_t reader = {core_str_from_cstr("  \xD0\x90 \xC2\xA0" "B "), 0, false};
    CHECK_EQ_U64(test, desknames_next(&reader), 'a');
    CHECK_EQ_U64(test, desknames_next(&reader), ' ');
    CHECK_EQ_U64(test, desknames_next(&reader), 'b');
    CHECK_EQ_U64(test, desknames_next(&reader), 0x300000);
    CHECK_EQ_U64(test, desknames_next(&reader), 0x300000);
}

static void desknames_test_hides(ctest_t *test) {
    CHECK(test, !desknames_hides(core_str_from_cstr("Pay\xC2\xA0now")));
    CHECK(test, !desknames_hides(core_str_from_cstr("")));
    CHECK(test, desknames_hides(core_str_from_cstr("Pay\nnow")));
    CHECK(test, desknames_hides(core_str_from_cstr("Pay\xE2\x80\x8B")));
    CHECK(test, desknames_hides(core_str_from_cstr("Pay\xEF\xB8\x8F")));
    CHECK(test, desknames_hides(core_str_from_cstr("Pay\x7F")));
}

static void desknames_test_mixes(ctest_t *test) {
    CHECK(test, desknames_mixes(core_str_from_cstr("Go \xD0\xA0" "ay")));
    CHECK(test, desknames_mixes(core_str_from_cstr("\xD0\xA0\xE2\x80\x8B" "ay")));
    CHECK(test, !desknames_mixes(core_str_from_cstr("\xD0\xA0 ay")));
    CHECK(test, !desknames_mixes(core_str_from_cstr("SMS-\xD0\xBA\xD0\xBE\xD0\xB4")));
}

static void desknames_test_different_names_differ(ctest_t *test) {
    desknames_expect_same(test, "Pay", "Pay now", false);
    desknames_expect_same(test, "Pay", "", false);
    desknames_expect_same(test, "", "", true);
    desknames_expect_same(test, "Paynow", "Pay now", false);
    desknames_expect_same(test, "Pay n0w", "Pay now", false);
    desknames_expect_same(test, "\xFF", "\xFE", false);
}

CTEST_SUITE("desknames",
            {"plain_names_valid", desknames_test_plain_names_valid},
            {"spaces", desknames_test_spaces},
            {"ranges_refused", desknames_test_ranges_refused},
            {"hidden_and_broken_refused", desknames_test_hidden_and_broken_refused},
            {"two_alphabets_in_one_word", desknames_test_two_alphabets_in_one_word},
            {"case_folds", desknames_test_case_folds},
            {"twins_fold", desknames_test_twins_fold},
            {"page_letters_fold", desknames_test_page_letters_fold},
            {"reader_gives_letters", desknames_test_reader_gives_letters},
            {"hides", desknames_test_hides},
            {"mixes", desknames_test_mixes},
            {"different_names_differ", desknames_test_different_names_differ})
