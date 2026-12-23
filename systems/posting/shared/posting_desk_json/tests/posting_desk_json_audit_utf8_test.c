#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_utf8_out[8192];

static void posting_desk_json_audit_utf8_check_body(ctest_t *test, const char *text, uint32_t expected_count) {
    posting_desk_json_fields fields = {.body_text = core_str_from_cstr(text)};
    posting_desk_json_result res = posting_desk_json_build(&fields, posting_desk_json_audit_utf8_out,
                                                           sizeof posting_desk_json_audit_utf8_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, expected_count);
    CHECK_EQ_STR(test, res.first_field, "body_text");
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_U64(test, res.bytes, 0u);
}

static void posting_desk_json_audit_utf8_overlong_counted(ctest_t *test) {
    posting_desk_json_audit_utf8_check_body(test, "\xE0\x80\x80", 3u);
    posting_desk_json_audit_utf8_check_body(test, "\xC0\xAF", 2u);
    posting_desk_json_audit_utf8_check_body(test, "\xF0\x80\x80\x80", 4u);
}

static void posting_desk_json_audit_utf8_surrogate_counted(ctest_t *test) {
    posting_desk_json_audit_utf8_check_body(test, "\xED\xA0\x80", 3u);
    posting_desk_json_audit_utf8_check_body(test, "\xED\xBF\xBF", 3u);
}

static void posting_desk_json_audit_utf8_truncated_at_field_end_counted(ctest_t *test) {
    posting_desk_json_fields fields = {
        .body_text = core_str_from_cstr("ok\xE2\x82"),
        .lineup = core_str_from_cstr("next"),
    };
    posting_desk_json_result res;
    posting_desk_json_audit_utf8_check_body(test, "\xC3", 1u);
    posting_desk_json_audit_utf8_check_body(test, "\xE2\x82", 2u);
    posting_desk_json_audit_utf8_check_body(test, "\xF0\x9F\x8E", 3u);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_utf8_out, sizeof posting_desk_json_audit_utf8_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 2u);
    CHECK_EQ_STR(test, res.first_field, "body_text");
    CHECK_EQ_U64(test, res.field_count, 2u);
}

static void posting_desk_json_audit_utf8_lone_continuation_counted(ctest_t *test) {
    posting_desk_json_audit_utf8_check_body(test, "\x80", 1u);
    posting_desk_json_audit_utf8_check_body(test, "a\xBFz", 1u);
}

static void posting_desk_json_audit_utf8_above_u10ffff_counted(ctest_t *test) {
    posting_desk_json_audit_utf8_check_body(test, "\xF4\x90\x80\x80", 4u);
    posting_desk_json_audit_utf8_check_body(test, "\xF5\x80\x80\x80", 4u);
}

static void posting_desk_json_audit_utf8_valid_multibyte_counts_once(ctest_t *test) {
    posting_desk_json_audit_utf8_check_body(test, "\xC2\x85", 1u);
    posting_desk_json_audit_utf8_check_body(test, "\xE2\x80\xAE", 1u);
    posting_desk_json_audit_utf8_check_body(test, "\xE2\x81\xA6", 1u);
    posting_desk_json_audit_utf8_check_body(test, "a\x7F\rz", 2u);
}

static void posting_desk_json_audit_utf8_first_field_title_wins(ctest_t *test) {
    posting_desk_json_ticket ticket = {.name = core_str_from_cstr("\xE2\x80\xAE")};
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("\xE2\x80\xAE"),
        .short_text = core_str_from_cstr("\xE2\x80\xAE"),
        .body_text = core_str_from_cstr("\xE2\x80\xAE"),
        .lineup = core_str_from_cstr("\xE2\x80\xAE"),
        .dress_code = core_str_from_cstr("\xE2\x80\xAE"),
        .tickets = &ticket,
        .ticket_count = 1u,
    };
    posting_desk_json_result res =
        posting_desk_json_build(&fields, posting_desk_json_audit_utf8_out, sizeof posting_desk_json_audit_utf8_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 6u);
    CHECK_EQ_STR(test, res.first_field, "title");
    CHECK_EQ_U64(test, res.field_count, 6u);
}

static void posting_desk_json_audit_utf8_first_field_short_text_wins(ctest_t *test) {
    posting_desk_json_ticket ticket = {.name = core_str_from_cstr("\xE2\x80\xAE")};
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Clean"),
        .short_text = core_str_from_cstr("\xE2\x80\xAE"),
        .body_text = core_str_from_cstr("\xE2\x80\xAE"),
        .lineup = core_str_from_cstr("\xE2\x80\xAE"),
        .dress_code = core_str_from_cstr("\xE2\x80\xAE"),
        .tickets = &ticket,
        .ticket_count = 1u,
    };
    posting_desk_json_result res =
        posting_desk_json_build(&fields, posting_desk_json_audit_utf8_out, sizeof posting_desk_json_audit_utf8_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 5u);
    CHECK_EQ_STR(test, res.first_field, "short_text");
    CHECK_EQ_U64(test, res.field_count, 6u);
}

static void posting_desk_json_audit_utf8_first_field_lineup_wins(ctest_t *test) {
    posting_desk_json_ticket ticket = {.name = core_str_from_cstr("\xE2\x80\xAE")};
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Clean"),
        .short_text = core_str_from_cstr("Clean"),
        .body_text = core_str_from_cstr("Clean"),
        .lineup = core_str_from_cstr("\xE2\x80\xAE"),
        .dress_code = core_str_from_cstr("\xE2\x80\xAE"),
        .tickets = &ticket,
        .ticket_count = 1u,
    };
    posting_desk_json_result res =
        posting_desk_json_build(&fields, posting_desk_json_audit_utf8_out, sizeof posting_desk_json_audit_utf8_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 3u);
    CHECK_EQ_STR(test, res.first_field, "lineup");
    CHECK_EQ_U64(test, res.field_count, 6u);
}

static void posting_desk_json_audit_utf8_first_field_dress_code_wins(ctest_t *test) {
    posting_desk_json_ticket ticket = {.name = core_str_from_cstr("\xE2\x80\xAE")};
    posting_desk_json_fields fields = {
        .title = core_str_from_cstr("Clean"),
        .short_text = core_str_from_cstr("Clean"),
        .body_text = core_str_from_cstr("Clean"),
        .lineup = core_str_from_cstr("Clean"),
        .dress_code = core_str_from_cstr("\xE2\x80\xAE"),
        .tickets = &ticket,
        .ticket_count = 1u,
    };
    posting_desk_json_result res =
        posting_desk_json_build(&fields, posting_desk_json_audit_utf8_out, sizeof posting_desk_json_audit_utf8_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 2u);
    CHECK_EQ_STR(test, res.first_field, "dress_code");
    CHECK_EQ_U64(test, res.field_count, 6u);
}

CTEST_SUITE("posting_desk_json_audit_utf8",
            {"utf8_overlong_counted", posting_desk_json_audit_utf8_overlong_counted},
            {"utf8_surrogate_counted", posting_desk_json_audit_utf8_surrogate_counted},
            {"utf8_truncated_at_field_end_counted", posting_desk_json_audit_utf8_truncated_at_field_end_counted},
            {"utf8_lone_continuation_counted", posting_desk_json_audit_utf8_lone_continuation_counted},
            {"utf8_above_u10ffff_counted", posting_desk_json_audit_utf8_above_u10ffff_counted},
            {"utf8_valid_multibyte_counts_once", posting_desk_json_audit_utf8_valid_multibyte_counts_once},
            {"utf8_first_field_title_wins", posting_desk_json_audit_utf8_first_field_title_wins},
            {"utf8_first_field_short_text_wins", posting_desk_json_audit_utf8_first_field_short_text_wins},
            {"utf8_first_field_lineup_wins", posting_desk_json_audit_utf8_first_field_lineup_wins},
            {"utf8_first_field_dress_code_wins", posting_desk_json_audit_utf8_first_field_dress_code_wins})
