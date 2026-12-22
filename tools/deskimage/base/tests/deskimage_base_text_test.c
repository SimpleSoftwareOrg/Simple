#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/deskimage/base/deskimage_base.h"

static const char dibase_test_text_sha_ones[] =
    "1111111111111111111111111111111111111111111111111111111111111111";
static const char dibase_test_text_sha_letters[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char dibase_test_text_name32[] = "abcdefghijklmnopqrstuvwxyz012345";
static const char dibase_test_text_name33[] = "abcdefghijklmnopqrstuvwxyz0123456";
static char dibase_test_text_sha_mutated[65];
static char dibase_test_text_label_buffer[80];
static char dibase_test_text_crop_buffer[160];

static int64_t dibase_test_text_flag(bool value) {
    return value ? 1 : 0;
}

static void dibase_test_text_expect(ctest_t *test, bool actual, bool expected) {
    CHECK_EQ_I64(test, dibase_test_text_flag(actual), dibase_test_text_flag(expected));
}

static core_str_t dibase_test_text_crop_token(const char *suffix) {
    size_t suffix_length = strlen(suffix);
    memcpy(dibase_test_text_crop_buffer, dibase_test_text_sha_ones, 64u);
    memcpy(dibase_test_text_crop_buffer + 64u, suffix, suffix_length);
    return (core_str_t){dibase_test_text_crop_buffer, 64u + suffix_length};
}

static core_str_t dibase_test_text_crop_upper(void) {
    memset(dibase_test_text_crop_buffer, 'A', 64u);
    memcpy(dibase_test_text_crop_buffer + 64u, ":5", 3u);
    return (core_str_t){dibase_test_text_crop_buffer, 66u};
}

static core_str_t dibase_test_text_label(size_t length) {
    memset(dibase_test_text_label_buffer, 'a', length);
    dibase_test_text_label_buffer[length] = '\0';
    return (core_str_t){dibase_test_text_label_buffer, length};
}

static void dibase_test_text_parse_ok(ctest_t *test, const char *text, uint64_t expected) {
    uint64_t value = 12345u;
    bool parsed = deskimage_text_parse_uint(core_str_from_cstr(text), &value);
    CHECK_EQ_I64(test, dibase_test_text_flag(parsed), 1);
    CHECK_EQ_U64(test, value, expected);
}

static void dibase_test_text_parse_refused(ctest_t *test, const char *text) {
    uint64_t value = 12345u;
    bool parsed = deskimage_text_parse_uint(core_str_from_cstr(text), &value);
    CHECK_EQ_I64(test, dibase_test_text_flag(parsed), 0);
    CHECK_EQ_U64(test, value, 12345u);
}

static void dibase_test_text_name_length_and_character_edges(ctest_t *test) {
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("abc")), true);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("a_b")), true);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr(dibase_test_text_name32)), true);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("ab")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr(dibase_test_text_name33)), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("Abc")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("1bc")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("_bc")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("a-b")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("aBc")), false);
    dibase_test_text_expect(test, deskimage_text_matches_name(core_str_from_cstr("a.b")), false);
    core_str_t missing = {NULL, 4u};
    dibase_test_text_expect(test, deskimage_text_matches_name(missing), false);
}

static void dibase_test_text_sha256_digits_and_length_edges(ctest_t *test) {
    dibase_test_text_expect(test, deskimage_text_matches_sha256(
                                      core_str_from_cstr(dibase_test_text_sha_ones)), true);
    dibase_test_text_expect(test, deskimage_text_matches_sha256(
                                      core_str_from_cstr(dibase_test_text_sha_letters)), true);
    dibase_test_text_expect(test, deskimage_text_matches_sha256((core_str_t){dibase_test_text_sha_ones, 63u}),
                            false);
    dibase_test_text_expect(test, deskimage_text_matches_sha256((core_str_t){dibase_test_text_sha_ones, 65u}),
                            false);
    dibase_test_text_expect(test, deskimage_text_matches_sha256((core_str_t){NULL, 64u}), false);
    memcpy(dibase_test_text_sha_mutated, dibase_test_text_sha_letters, 65u);
    dibase_test_text_sha_mutated[10] = 'A';
    dibase_test_text_expect(test, deskimage_text_matches_sha256(
                                      core_str_from_cstr(dibase_test_text_sha_mutated)), false);
    dibase_test_text_sha_mutated[10] = 'g';
    dibase_test_text_expect(test, deskimage_text_matches_sha256(
                                      core_str_from_cstr(dibase_test_text_sha_mutated)), false);
}

static void dibase_test_text_crop_ref_accepts_none_tolerance_and_delta(ctest_t *test) {
    static const char *const suffixes[] = {":0", ":100", ":5:0", ":5:255", ":100:255"};
    dibase_test_text_expect(test, deskimage_text_matches_crop_ref(core_str_from_cstr("none")), true);
    for (size_t index = 0; index < sizeof suffixes / sizeof suffixes[0]; index++) {
        dibase_test_text_expect(test, deskimage_text_matches_crop_ref(
                                          dibase_test_text_crop_token(suffixes[index])), true);
    }
}

static void dibase_test_text_crop_ref_refuses_malformed_and_out_of_range(ctest_t *test) {
    static const char *const suffixes[] = {
        ":101", ":5:256", ":05", ":5:05", ":", ":5:", ":5:1:2", ":5:-1", ":5:+1", ":5: 5", ""
    };
    for (size_t index = 0; index < sizeof suffixes / sizeof suffixes[0]; index++) {
        dibase_test_text_expect(test, deskimage_text_matches_crop_ref(
                                          dibase_test_text_crop_token(suffixes[index])), false);
    }
    dibase_test_text_expect(test, deskimage_text_matches_crop_ref(core_str_from_cstr("none:5")), false);
    dibase_test_text_expect(test, deskimage_text_matches_crop_ref(dibase_test_text_crop_upper()), false);
    dibase_test_text_expect(test, deskimage_text_matches_crop_ref(
                                      (core_str_t){dibase_test_text_sha_ones, 64u}), false);
}

static void dibase_test_text_control_label_length_and_printable_edges(ctest_t *test) {
    dibase_test_text_expect(test, deskimage_text_matches_control_label(
                                      dibase_test_text_label(64u)), true);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(
                                      dibase_test_text_label(65u)), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("!")), true);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("~")), true);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("a b")), true);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr(" ")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr(" a")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("a ")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("a\tb")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("\x1f")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("\x7f")), false);
    dibase_test_text_expect(test, deskimage_text_matches_control_label(core_str_from_cstr("\x80")), false);
}

static void dibase_test_text_uint_matcher_edges(ctest_t *test) {
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("0")), true);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("1")), true);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("10")), true);
    dibase_test_text_expect(test, deskimage_text_matches_uint(
                                      core_str_from_cstr("18446744073709551615")), true);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("00")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("01")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("-1")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("+1")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("1a")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr(" 1")), false);
    dibase_test_text_expect(test, deskimage_text_matches_uint(core_str_from_cstr("1 ")), false);
    core_str_t missing = {NULL, 1u};
    dibase_test_text_expect(test, deskimage_text_matches_uint(missing), false);
}

static void dibase_test_text_uint_parse_values_and_saturation(ctest_t *test) {
    dibase_test_text_parse_ok(test, "0", 0u);
    dibase_test_text_parse_ok(test, "1", 1u);
    dibase_test_text_parse_ok(test, "255", 255u);
    dibase_test_text_parse_ok(test, "18446744073709551615", 18446744073709551615ULL);
    dibase_test_text_parse_ok(test, "18446744073709551616", 18446744073709551615ULL);
    dibase_test_text_parse_refused(test, "");
    dibase_test_text_parse_refused(test, "00");
    dibase_test_text_parse_refused(test, "01");
    dibase_test_text_parse_refused(test, "-1");
    dibase_test_text_parse_refused(test, "+1");
    dibase_test_text_parse_refused(test, "1a");
    dibase_test_text_parse_refused(test, " 1");
    bool parsed = deskimage_text_parse_uint(core_str_from_cstr("1"), NULL);
    CHECK_EQ_I64(test, dibase_test_text_flag(parsed), 0);
}

static void dibase_test_text_closed_sets_first_last_and_missing(ctest_t *test) {
    dibase_test_text_expect(test, deskimage_text_is_field(core_str_from_cstr("title")), true);
    dibase_test_text_expect(test, deskimage_text_is_field(core_str_from_cstr("event_url")), true);
    dibase_test_text_expect(test, deskimage_text_is_field(core_str_from_cstr("event_subtitle")), false);
    dibase_test_text_expect(test, deskimage_text_is_media(core_str_from_cstr("image_1")), true);
    dibase_test_text_expect(test, deskimage_text_is_media(core_str_from_cstr("image_4")), true);
    dibase_test_text_expect(test, deskimage_text_is_media(core_str_from_cstr("image_5")), false);
    dibase_test_text_expect(test, deskimage_text_is_key(core_str_from_cstr("Enter")), true);
    dibase_test_text_expect(test, deskimage_text_is_key(core_str_from_cstr("Space")), true);
    dibase_test_text_expect(test, deskimage_text_is_key(core_str_from_cstr("Ctrl+W")), false);
    dibase_test_text_expect(test, deskimage_text_is_qid(core_str_from_cstr("session_alive")), true);
    dibase_test_text_expect(test, deskimage_text_is_qid(core_str_from_cstr("choose_next_step")), true);
    dibase_test_text_expect(test, deskimage_text_is_qid(core_str_from_cstr("choose_next")), false);
    dibase_test_text_expect(test, deskimage_text_is_precond(core_str_from_cstr("session_alive")), true);
    dibase_test_text_expect(test, deskimage_text_is_precond(core_str_from_cstr("host_allowed")), true);
    dibase_test_text_expect(test, deskimage_text_is_precond(core_str_from_cstr("host_blocked")), false);
    dibase_test_text_expect(test, deskimage_text_is_step_kind(core_str_from_cstr("move")), true);
    dibase_test_text_expect(test, deskimage_text_is_step_kind(core_str_from_cstr("wait")), true);
    dibase_test_text_expect(test, deskimage_text_is_step_kind(core_str_from_cstr("scroll")), false);
    dibase_test_text_expect(test, deskimage_text_is_preview_item(core_str_from_cstr("title")), true);
    dibase_test_text_expect(test, deskimage_text_is_preview_item(core_str_from_cstr("image_4")), true);
    dibase_test_text_expect(test, deskimage_text_is_preview_item(core_str_from_cstr("image_5")), false);
}

static void dibase_test_text_ascii_lower_matches_exact_words(ctest_t *test) {
    dibase_test_text_expect(test, deskimage_text_ascii_lower_matches(
                                      core_str_from_cstr("session_alive"), "session_alive"), true);
    dibase_test_text_expect(test, deskimage_text_ascii_lower_matches(core_str_from_cstr(""), ""), true);
    dibase_test_text_expect(test, deskimage_text_ascii_lower_matches(
                                      core_str_from_cstr("Session_alive"), "session_alive"), false);
    dibase_test_text_expect(test, deskimage_text_ascii_lower_matches(
                                      core_str_from_cstr("session"), "session_alive"), false);
    dibase_test_text_expect(test, deskimage_text_ascii_lower_matches(
                                      core_str_from_cstr("session_alive "), "session_alive"), false);
    dibase_test_text_expect(test, deskimage_text_ascii_lower_matches(
                                      core_str_from_cstr("session_alive"), "session"), false);
}

static void dibase_test_text_limits_are_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, DESKIMAGE_DEFAULT_INTERFACE_BYTES, 15);
    CHECK_EQ_U64(test, DESKIMAGE_MIN_HOSTNAME_BYTES, 4);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_HOSTNAME_BYTES, 128);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_LABEL_BYTES, 63);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_CROP_TOLERANCE, 100);
    CHECK_EQ_U64(test, DESKIMAGE_MAX_CROP_DELTA, 255);
    CHECK_EQ_U64(test, DESKIMAGE_NAME_MIN_BYTES, 3);
    CHECK_EQ_U64(test, DESKIMAGE_NAME_MAX_BYTES, 32);
    CHECK_EQ_U64(test, DESKIMAGE_NAME_CAP, 33);
    CHECK_EQ_U64(test, DESKIMAGE_LABEL_MAX_BYTES, 64);
    CHECK_EQ_U64(test, DESKIMAGE_SHA256_HEX_BYTES, 64);
    CHECK_EQ_U64(test, DESKIMAGE_ERROR_BYTES, 1024);
    CHECK_EQ_U64(test, DESKIMAGE_FORMAT_VERSION, 1);
    CHECK_EQ_U64(test, DESKIMAGE_FRAME_WIDTH, 1280);
    CHECK_EQ_U64(test, DESKIMAGE_FRAME_HEIGHT, 800);
    CHECK_EQ_U64(test, DESKIMAGE_TOKEN_CAP, 16);
}

CTEST_SUITE("deskimage_base_text",
    {"name_length_and_character_edges", dibase_test_text_name_length_and_character_edges},
    {"sha256_digits_and_length_edges", dibase_test_text_sha256_digits_and_length_edges},
    {"crop_ref_accepts_none_tolerance_and_delta",
     dibase_test_text_crop_ref_accepts_none_tolerance_and_delta},
    {"crop_ref_refuses_malformed_and_out_of_range",
     dibase_test_text_crop_ref_refuses_malformed_and_out_of_range},
    {"control_label_length_and_printable_edges",
     dibase_test_text_control_label_length_and_printable_edges},
    {"uint_matcher_edges", dibase_test_text_uint_matcher_edges},
    {"uint_parse_values_and_saturation", dibase_test_text_uint_parse_values_and_saturation},
    {"closed_sets_first_last_and_missing", dibase_test_text_closed_sets_first_last_and_missing},
    {"ascii_lower_matches_exact_words", dibase_test_text_ascii_lower_matches_exact_words},
    {"limits_are_pinned_by_value", dibase_test_text_limits_are_pinned_by_value})
