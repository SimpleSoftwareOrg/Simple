#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_text/icash_text.h"

static core_str_t text(const char *literal) {
    return core_str_from_cstr(literal);
}

static bool cents_are(const char *literal, int64_t expected) {
    int64_t cents = -1;
    return icash_text_cents(text(literal), &cents) && cents == expected;
}

static bool cents_refused(const char *literal) {
    int64_t cents = 0;
    return !icash_text_cents(text(literal), &cents);
}

static bool digits_are(const char *literal, uint32_t expected) {
    uint32_t value = 0;
    return icash_text_digits(text(literal), &value) && value == expected;
}

typedef struct number_case {
    const char *literal;
    int64_t value;
} number_case;

static const number_case rounded[] = {
    {"6.50", 650},  {"9.000000", 900}, {"0.005", 1},   {"-0.005", -1},  {"0.0049", 0},
    {"-0.0049", 0}, {"2.345", 235},    {"12", 1200},   {"007.1", 710},  {"9999999999999.999999", 1000000000000000},
};

static const char *const refused[] = {"", "-", ".5", "5.", "+1", "1e2", "1.2345678", "12345678901234", "1,5", " 1"};

static const number_case units[] = {
    {"2.00000", 200000}, {"1.5", 150000}, {"0.000005", 1}, {"-0.000005", -1}, {"0.000004", 0}, {"3", 300000},
    {"9999999999999.999999", 1000000000000000000},
};

static const char *const digits_refused[] = {"", "-1", "4294967296", "00000000001", "12a", " 1", "1.0", "99999999999"};

static void t_cents_round_half_away_from_zero(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof rounded / sizeof rounded[0]; index++) {
        CHECK(test, cents_are(rounded[index].literal, rounded[index].value));
    }
}

static void t_cents_refuse_what_the_money_pattern_does_not_match(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, cents_refused(refused[index]));
    }
}

static bool units_are(const char *literal, int64_t expected) {
    int64_t value = -1;
    return icash_text_units(text(literal), &value) && value == expected;
}

static void t_units_keep_five_places_and_refuse_the_same_texts(ctest_t *test) {
    int64_t value = 77;
    for (uint32_t index = 0; index < sizeof units / sizeof units[0]; index++) {
        CHECK(test, units_are(units[index].literal, units[index].value));
    }
    for (uint32_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK(test, !icash_text_units(text(refused[index]), &value));
    }
    CHECK_EQ_I64(test, value, 77);
}

static void t_digits_read_a_u32_and_nothing_else(ctest_t *test) {
    uint32_t value = 7;
    CHECK(test, digits_are("0", 0));
    CHECK(test, digits_are("0000000042", 42));
    CHECK(test, digits_are("4294967295", UINT32_MAX));
    for (uint32_t index = 0; index < sizeof digits_refused / sizeof digits_refused[0]; index++) {
        CHECK(test, !icash_text_digits(text(digits_refused[index]), &value));
    }
    CHECK_EQ_U64(test, value, 7);
}

static void t_cut_ends_on_a_character_boundary(ctest_t *test) {
    core_str_t cyrillic = text("Лимонада");
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 5), 4);
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 6), 6);
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 1), 0);
    CHECK_EQ_U64(test, icash_text_cut(cyrillic, 100), cyrillic.len);
    CHECK_EQ_U64(test, icash_text_cut(text("abcdef"), 4), 4);
    CHECK_EQ_U64(test, icash_text_cut(text("a€b"), 3), 1);
    CHECK_EQ_U64(test, icash_text_cut(text("abc"), 0), 0);
}

static void t_parts_split_on_commas(ctest_t *test) {
    core_str_t rest = text("1,22,"), part;
    CHECK(test, icash_text_next_part(&rest, &part) && part.len == 1 && memcmp(part.ptr, "1", 1) == 0);
    CHECK(test, icash_text_next_part(&rest, &part) && part.len == 2 && memcmp(part.ptr, "22", 2) == 0);
    CHECK(test, icash_text_next_part(&rest, &part) && part.len == 0);
    CHECK(test, !icash_text_next_part(&rest, &part));
}

static void t_a_copy_is_cut_and_refuses_a_nul(ctest_t *test) {
    char target[6];
    bool cut = false;
    core_str_t with_nul = {"a\0b", 3};
    CHECK(test, icash_text_copy_cut(text("Лимонада"), target, sizeof target, &cut) && cut);
    CHECK(test, memcmp(target, "Лим", 6) == 0);
    CHECK(test, icash_text_copy_cut(text("abc"), target, sizeof target, &cut) && !cut);
    CHECK(test, memcmp(target, "abc\0\0\0", 6) == 0);
    CHECK(test, !icash_text_copy_cut(with_nul, target, sizeof target, &cut));
}

static bool signed_is(const char *literal, int32_t expected) {
    int32_t value = 0;
    return icash_text_signed(text(literal), &value) && value == expected;
}

static void t_a_signed_number_is_read_to_its_limits(ctest_t *test) {
    int32_t value = 7;
    CHECK(test, signed_is("-12", -12));
    CHECK(test, signed_is("2147483647", INT32_MAX));
    CHECK(test, signed_is("-2147483648", INT32_MIN));
    CHECK(test, !icash_text_signed(text("2147483648"), &value));
    CHECK(test, !icash_text_signed(text("-2147483649"), &value));
    CHECK(test, !icash_text_signed(text("-"), &value));
    CHECK(test, !icash_text_signed(text("--1"), &value));
    CHECK(test, !icash_text_signed(text(""), &value));
    CHECK_EQ_I64(test, value, 7);
}

static void t_trimming_takes_only_the_outer_spaces(ctest_t *test) {
    core_str_t both = icash_text_trimmed(text("  a b  "));
    core_str_t lead = icash_text_lead_trimmed(text("  a b  "));
    CHECK(test, both.len == 3 && memcmp(both.ptr, "a b", 3) == 0);
    CHECK(test, lead.len == 5 && memcmp(lead.ptr, "a b  ", 5) == 0);
    CHECK_EQ_U64(test, icash_text_trimmed(text("   ")).len, 0);
}

CTEST_SUITE("icash_text",
            {"a_signed_number_is_read_to_its_limits", t_a_signed_number_is_read_to_its_limits},
            {"trimming_takes_only_the_outer_spaces", t_trimming_takes_only_the_outer_spaces},
            {"cents_round_half_away_from_zero", t_cents_round_half_away_from_zero},
            {"cents_refuse_what_the_money_pattern_does_not_match", t_cents_refuse_what_the_money_pattern_does_not_match},
            {"units_keep_five_places_and_refuse_the_same_texts", t_units_keep_five_places_and_refuse_the_same_texts},
            {"digits_read_a_u32_and_nothing_else", t_digits_read_a_u32_and_nothing_else},
            {"cut_ends_on_a_character_boundary", t_cut_ends_on_a_character_boundary},
            {"parts_split_on_commas", t_parts_split_on_commas},
            {"a_copy_is_cut_and_refuses_a_nul", t_a_copy_is_cut_and_refuses_a_nul})
