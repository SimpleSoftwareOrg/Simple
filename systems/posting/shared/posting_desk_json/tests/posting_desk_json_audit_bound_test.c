#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_bound_out[8200];
static char posting_desk_json_audit_bound_source[4090];
static char posting_desk_json_audit_bound_long[8206];

static void posting_desk_json_audit_bound_guard_intact(ctest_t *test, size_t start) {
    for (size_t idx = start; idx < sizeof posting_desk_json_audit_bound_out; idx++) {
        CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[idx], 0x5Au);
    }
}

static void posting_desk_json_audit_bound_exact_8192_and_8193(ctest_t *test) {
    posting_desk_json_fields fields = {0};
    posting_desk_json_result res;
    memset(posting_desk_json_audit_bound_source, '"', 4088u);
    fields.body_text = (core_str_t){posting_desk_json_audit_bound_source, 4088u};
    memset(posting_desk_json_audit_bound_out, 'Z', sizeof posting_desk_json_audit_bound_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_bound_out, sizeof posting_desk_json_audit_bound_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 8192u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_MEM(test, posting_desk_json_audit_bound_out, 14u, "{\"body_text\":\"", 14u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[8190], (unsigned char)'"');
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[8191], (unsigned char)'}');
    posting_desk_json_audit_bound_guard_intact(test, 8192u);
    posting_desk_json_audit_bound_source[4088] = 'a';
    fields.body_text = (core_str_t){posting_desk_json_audit_bound_source, 4089u};
    memset(posting_desk_json_audit_bound_out, 'Z', sizeof posting_desk_json_audit_bound_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_bound_out, sizeof posting_desk_json_audit_bound_out);
    CHECK_EQ_U64(test, res.status, 3u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK(test, res.first_field == NULL);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[8191], (unsigned char)'"');
    posting_desk_json_audit_bound_guard_intact(test, 8192u);
}

static void posting_desk_json_audit_bound_untypeable_beats_too_long(ctest_t *test) {
    posting_desk_json_fields fields = {0};
    posting_desk_json_result res;
    memset(posting_desk_json_audit_bound_long, 'a', 8200u);
    fields.body_text = (core_str_t){posting_desk_json_audit_bound_long, 8200u};
    fields.lineup = core_str_from_cstr("DJ \xE2\x80\xAE");
    memset(posting_desk_json_audit_bound_out, 'Z', sizeof posting_desk_json_audit_bound_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_bound_out, sizeof posting_desk_json_audit_bound_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.untypeable_count, 1u);
    CHECK_EQ_STR(test, res.first_field, "lineup");
    CHECK_EQ_U64(test, res.field_count, 2u);
    posting_desk_json_audit_bound_guard_intact(test, 8192u);
}

static void posting_desk_json_audit_bound_counts_untypeable_past_8192(ctest_t *test) {
    posting_desk_json_fields fields = {0};
    posting_desk_json_result res;
    memset(posting_desk_json_audit_bound_long, 'a', 8200u);
    memcpy(posting_desk_json_audit_bound_long + 8200u, "\xE2\x80\xAE\xE2\x80\xAE", 6u);
    fields.body_text = (core_str_t){posting_desk_json_audit_bound_long, 8206u};
    memset(posting_desk_json_audit_bound_out, 'Z', sizeof posting_desk_json_audit_bound_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_bound_out, sizeof posting_desk_json_audit_bound_out);
    CHECK_EQ_U64(test, res.status, 2u);
    CHECK_EQ_U64(test, res.untypeable_count, 2u);
    CHECK_EQ_STR(test, res.first_field, "body_text");
    CHECK_EQ_U64(test, res.field_count, 1u);
    posting_desk_json_audit_bound_guard_intact(test, 8192u);
}

static void posting_desk_json_audit_bound_small_capacity_stops_at_cap(ctest_t *test) {
    posting_desk_json_fields fields = {.title = core_str_from_cstr("abcdef")};
    posting_desk_json_result res;
    memset(posting_desk_json_audit_bound_out, 'Z', sizeof posting_desk_json_audit_bound_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_bound_out, 18u);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 18u);
    CHECK_EQ_MEM(test, posting_desk_json_audit_bound_out, 18u, "{\"title\":\"abcdef\"}", 18u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[18], 0x5Au);
    memset(posting_desk_json_audit_bound_out, 'Z', sizeof posting_desk_json_audit_bound_out);
    res = posting_desk_json_build(&fields, posting_desk_json_audit_bound_out, 17u);
    CHECK_EQ_U64(test, res.status, 3u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[17], 0x5Au);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_bound_out[8199], 0x5Au);
}

CTEST_SUITE("posting_desk_json_audit_bound",
            {"bound_exact_8192_and_8193", posting_desk_json_audit_bound_exact_8192_and_8193},
            {"bound_untypeable_beats_too_long", posting_desk_json_audit_bound_untypeable_beats_too_long},
            {"bound_counts_untypeable_past_8192", posting_desk_json_audit_bound_counts_untypeable_past_8192},
            {"bound_small_capacity_stops_at_cap", posting_desk_json_audit_bound_small_capacity_stops_at_cap})
