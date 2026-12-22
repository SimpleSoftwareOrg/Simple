#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

static char posting_desk_json_audit_api_out[128];

static void posting_desk_json_audit_api_reset(void) {
    memset(posting_desk_json_audit_api_out, 'Z', sizeof posting_desk_json_audit_api_out);
}

static void posting_desk_json_audit_api_guard(ctest_t *test, size_t start) {
    for (size_t idx = start; idx < sizeof posting_desk_json_audit_api_out; idx++) {
        CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_api_out[idx], 0x5Au);
    }
}

static void posting_desk_json_audit_api_build_bad_arg_no_write(ctest_t *test) {
    posting_desk_json_fields fields = {.title = core_str_from_cstr("Show")};
    posting_desk_json_result res;
    posting_desk_json_audit_api_reset();
    res = posting_desk_json_build(NULL, posting_desk_json_audit_api_out, sizeof posting_desk_json_audit_api_out);
    CHECK_EQ_U64(test, res.status, 1u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.untypeable_count, 0u);
    CHECK_EQ_U64(test, res.field_count, 0u);
    CHECK(test, res.first_field == NULL);
    posting_desk_json_audit_api_guard(test, 0u);
    posting_desk_json_audit_api_reset();
    res = posting_desk_json_build(&fields, NULL, sizeof posting_desk_json_audit_api_out);
    CHECK_EQ_U64(test, res.status, 1u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    posting_desk_json_audit_api_guard(test, 0u);
    posting_desk_json_audit_api_reset();
    res = posting_desk_json_build(&fields, posting_desk_json_audit_api_out, 0u);
    CHECK_EQ_U64(test, res.status, 1u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    posting_desk_json_audit_api_guard(test, 0u);
}

static void posting_desk_json_audit_api_empty_and_null_fields_omitted(ctest_t *test) {
    posting_desk_json_fields fields = {
        .title = {NULL, 5u},
        .short_text = {".", 0u},
        .body_text = core_str_from_cstr("Body"),
        .lineup = {NULL, 0u},
        .dress_code = core_str_from_cstr(""),
    };
    static const char expected[] = "{\"body_text\":\"Body\"}";
    posting_desk_json_result res;
    posting_desk_json_audit_api_reset();
    res = posting_desk_json_build(&fields, posting_desk_json_audit_api_out, sizeof posting_desk_json_audit_api_out);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 20u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK(test, res.first_field == NULL);
    CHECK_EQ_MEM(test, posting_desk_json_audit_api_out, res.bytes, expected, sizeof expected - 1u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_api_out[20], 0x5Au);
}

static void posting_desk_json_audit_api_writer_helpers_zero_capacity(ctest_t *test) {
    posting_desk_json_writer writer;
    posting_desk_json_fields fields = {.title = core_str_from_cstr("Show")};
    posting_desk_json_ticket row = {.name = core_str_from_cstr("Row"), .price = 0};
    posting_desk_json_result res;
    posting_desk_json_audit_api_reset();
    posting_desk_json_begin(&writer, posting_desk_json_audit_api_out, 0u);
    posting_desk_json_put_core(&writer, &fields);
    posting_desk_json_open_tickets(&writer);
    posting_desk_json_put_ticket(&writer, 0u, &row);
    posting_desk_json_put_ticket(&writer, 1u, &row);
    posting_desk_json_close_tickets(&writer);
    res = posting_desk_json_finish(&writer);
    CHECK_EQ_U64(test, res.status, 3u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.untypeable_count, 0u);
    CHECK_EQ_U64(test, res.field_count, 2u);
    CHECK(test, res.first_field == NULL);
    posting_desk_json_audit_api_guard(test, 0u);
}

static void posting_desk_json_audit_api_writer_null_output_zero_capacity(ctest_t *test) {
    posting_desk_json_writer writer;
    posting_desk_json_fields fields = {.title = core_str_from_cstr("Show")};
    posting_desk_json_result res;
    posting_desk_json_begin(&writer, NULL, 0u);
    posting_desk_json_put_core(&writer, &fields);
    posting_desk_json_open_tickets(&writer);
    posting_desk_json_close_tickets(&writer);
    res = posting_desk_json_finish(&writer);
    CHECK_EQ_U64(test, res.status, 3u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.field_count, 2u);
}

static void posting_desk_json_audit_api_writer_small_buffer_bound(ctest_t *test) {
    posting_desk_json_writer writer;
    posting_desk_json_fields fields = {.title = core_str_from_cstr("Show")};
    posting_desk_json_result res;
    posting_desk_json_audit_api_reset();
    posting_desk_json_begin(&writer, posting_desk_json_audit_api_out, 15u);
    posting_desk_json_put_core(&writer, &fields);
    res = posting_desk_json_finish(&writer);
    CHECK_EQ_U64(test, res.status, 3u);
    CHECK_EQ_U64(test, res.bytes, 0u);
    CHECK_EQ_U64(test, res.field_count, 1u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_api_out[15], 0x5Au);
    posting_desk_json_audit_api_reset();
    posting_desk_json_begin(&writer, posting_desk_json_audit_api_out, 16u);
    posting_desk_json_put_core(&writer, &fields);
    res = posting_desk_json_finish(&writer);
    CHECK_EQ_U64(test, res.status, 0u);
    CHECK_EQ_U64(test, res.bytes, 16u);
    CHECK_EQ_MEM(test, posting_desk_json_audit_api_out, res.bytes, "{\"title\":\"Show\"}", 16u);
    CHECK_EQ_U64(test, (unsigned char)posting_desk_json_audit_api_out[16], 0x5Au);
}

CTEST_SUITE("posting_desk_json_audit_api",
            {"api_build_bad_arg_no_write", posting_desk_json_audit_api_build_bad_arg_no_write},
            {"api_empty_and_null_fields_omitted", posting_desk_json_audit_api_empty_and_null_fields_omitted},
            {"api_writer_helpers_zero_capacity", posting_desk_json_audit_api_writer_helpers_zero_capacity},
            {"api_writer_null_output_zero_capacity", posting_desk_json_audit_api_writer_null_output_zero_capacity},
            {"api_writer_small_buffer_bound", posting_desk_json_audit_api_writer_small_buffer_bound})
