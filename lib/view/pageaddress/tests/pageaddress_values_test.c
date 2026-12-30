#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageaddress/tests/kit.h"

static bool address_taken(const char *pattern, const char *value) {
    static char full[256];
    static pageaddress_row row;
    static char shape[64];
    pageaddress address;
    int shaped = snprintf(shape, sizeof shape, "/v/%s", pattern);
    int written = snprintf(full, sizeof full, "/v/%s", value);
    row = (pageaddress_row){"v", shape, NULL, "t", "h", 0, 0, {0}, NULL};
    if (shaped < 0 || written < 0) return false;
    return pageaddress_read(&row, 1, core_str_from_cstr(full), &address);
}

static void address_check_all(ctest_t *test, const char *pattern, const char *const *values, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, address_taken(pattern, values[index]));
}

static void address_check_none(ctest_t *test, const char *pattern, const char *const *values, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, !address_taken(pattern, values[index]));
}

static void t_a_night_is_a_real_day_from_2020_to_2099(ctest_t *test) {
    static const char *const good[] = {"2020-01-01", "2024-02-29", "2099-12-31"};
    static const char *const bad[] = {"2019-12-31", "2100-01-01", "2026-02-29", "2026-13-01", "2026-1-01", "20260101"};
    address_check_all(test, "{night}", good, 3);
    address_check_none(test, "{night}", bad, 6);
}

static void t_a_month_is_from_2020_to_2099(ctest_t *test) {
    static const char *const good[] = {"2020-01", "2099-12"};
    static const char *const bad[] = {"2019-12", "2100-01", "2026-00", "2026-13", "2026-1", "2026-12-01"};
    address_check_all(test, "{month}", good, 2);
    address_check_none(test, "{month}", bad, 6);
}

static void t_a_number_is_1_to_4294967295_without_a_leading_zero(ctest_t *test) {
    static const char *const good[] = {"1", "10", "4294967295"};
    static const char *const bad[] = {"0", "01", "4294967296", "99999999999", "-1", "1a", "+1"};
    address_check_all(test, "{number}", good, 3);
    address_check_none(test, "{number}", bad, 7);
}

static void t_an_id_is_a_uuid_in_small_letters(ctest_t *test) {
    static const char *const good[] = {"0f8a1b2c-3d4e-4f60-8a9b-0123456789ab"};
    static const char *const bad[] = {"0F8a1b2c-3d4e-4f60-8a9b-0123456789ab", "0f8a1b2c3d4e-4f60-8a9b-0123456789abc",
                                      "0f8a1b2c-3d4e-4f60-8a9b-0123456789a", "0f8a1b2c-3d4e-4f60-8a9b-0123456789abc",
                                      "0f8a1b2g-3d4e-4f60-8a9b-0123456789ab"};
    address_check_all(test, "{id}", good, 1);
    address_check_none(test, "{id}", bad, 5);
}

static void t_a_name_is_a_letter_and_up_to_23_more_without_two_underscores(ctest_t *test) {
    static const char *const good[] = {"a", "a_b9", "abcdefghijklmnopqrstuvwx"};
    static const char *const bad[] = {"", "9a", "_a", "a__b", "A", "a-b", "abcdefghijklmnopqrstuvwxy"};
    address_check_all(test, "{name}", good, 3);
    address_check_none(test, "{name}", bad, 7);
}

static void t_an_own_name_is_1_to_21_bytes(ctest_t *test) {
    static const char *const good[] = {"1", "_", "a__b", "abcdefghijklmnopqrstu"};
    static const char *const bad[] = {"abcdefghijklmnopqrstuv", "A", "a-b"};
    address_check_all(test, "{own}", good, 4);
    address_check_none(test, "{own}", bad, 3);
}

static void t_a_till_is_up_to_10_digits_with_or_without_new(ctest_t *test) {
    static const char *const good[] = {"1", "0", "1234567890", "new-1", "new-1234567890"};
    static const char *const bad[] = {"12345678901", "new-12345678901", "new-", "new1", "new-a", "-1"};
    address_check_all(test, "{till}", good, 5);
    address_check_none(test, "{till}", bad, 6);
}

static void t_an_eik_is_9_or_13_digits(ctest_t *test) {
    static const char *const good[] = {"123456789", "1234567890123"};
    static const char *const bad[] = {"12345678", "1234567890", "123456789012", "12345678901234", "12345678a"};
    address_check_all(test, "{eik}", good, 2);
    address_check_none(test, "{eik}", bad, 5);
}

static void t_a_place_is_0_to_9999_without_a_leading_zero(ctest_t *test) {
    static const char *const good[] = {"0", "1", "9999"};
    static const char *const bad[] = {"10000", "00", "01", "a"};
    address_check_all(test, "{place}", good, 3);
    address_check_none(test, "{place}", bad, 4);
}

static void t_a_form_is_32_small_hex_bytes(ctest_t *test) {
    static const char *const good[] = {"0123456789abcdef0123456789abcdef"};
    static const char *const bad[] = {"0123456789abcdef0123456789abcde", "0123456789abcdef0123456789abcdef0",
                                      "0123456789ABCDEF0123456789abcdef", "0123456789abcdeg0123456789abcdef"};
    address_check_all(test, "{form}", good, 1);
    address_check_none(test, "{form}", bad, 4);
}

static void t_a_field_is_a_name_or_a_name_and_a_row_number(ctest_t *test) {
    static const char *const good[] = {"a", "lines.1", "abcdefghijklmnopqrstuvwx.4294967295"};
    static const char *const bad[] = {"lines.0", "lines.", ".1", "lines.01", "a.b", "a.1.2", "lines.4294967296"};
    address_check_all(test, "{field}", good, 3);
    address_check_none(test, "{field}", bad, 7);
}

static void t_a_line_is_a_number_or_a_number_and_a_line_number(ctest_t *test) {
    static const char *const good[] = {"105", "105.17", "1.1", "4294967295.4294967295", "105.17.1", "4294967295.4294967295.4294967295"};
    static const char *const bad[] = {"0",        "105.",        ".17",         "105.0",         "105.017",    "0105.17",          "105,17", "a.1",
                                      "105.17.0", "105.4294967296", "105.17.01", "105.17.", "105..1", "105.17.1.1", "105.17.4294967296", "new-1"};
    address_check_all(test, "{line}", good, 6);
    address_check_none(test, "{line}", bad, 16);
}

CTEST_SUITE("pageaddress_values",
    { "a_night_is_a_real_day_from_2020_to_2099", t_a_night_is_a_real_day_from_2020_to_2099 },
    { "a_month_is_from_2020_to_2099", t_a_month_is_from_2020_to_2099 },
    { "a_number_is_1_to_4294967295_without_a_leading_zero", t_a_number_is_1_to_4294967295_without_a_leading_zero },
    { "an_id_is_a_uuid_in_small_letters", t_an_id_is_a_uuid_in_small_letters },
    { "a_name_is_a_letter_and_up_to_23_more", t_a_name_is_a_letter_and_up_to_23_more_without_two_underscores },
    { "an_own_name_is_1_to_21_bytes", t_an_own_name_is_1_to_21_bytes },
    { "a_till_is_up_to_10_digits_with_or_without_new", t_a_till_is_up_to_10_digits_with_or_without_new },
    { "an_eik_is_9_or_13_digits", t_an_eik_is_9_or_13_digits },
    { "a_place_is_0_to_9999_without_a_leading_zero", t_a_place_is_0_to_9999_without_a_leading_zero },
    { "a_form_is_32_small_hex_bytes", t_a_form_is_32_small_hex_bytes },
    { "a_field_is_a_name_or_a_name_and_a_row_number", t_a_field_is_a_name_or_a_name_and_a_row_number },
    { "a_line_is_a_number_or_a_number_and_a_line_number", t_a_line_is_a_number_or_a_number_and_a_line_number })
