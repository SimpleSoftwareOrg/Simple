#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/blobenc/https_blobenc.h"

static void t_json_string_escapes_quotes_slash_and_control_bytes(ctest_t *test) {
    unsigned char out[32];
    https_blob_sink sink = {.bytes = out, .used = 0, .limit = sizeof out};
    core_str_t source = {.ptr = "a\"\\\n", .len = 4};
    CHECK_EQ_I64(test, https_encode_blob(OUTCALL_BLOB_ENC_JSON_STRING, source, &sink), HTTPS_BLOB_OK);
    CHECK_EQ_U64(test, sink.used, 11);
    CHECK(test, memcmp(out, "a\\\"\\\\\\u000a", 11) == 0);
}

static void t_json_string_rejects_invalid_utf8_and_short_sink(ctest_t *test) {
    unsigned char out[4];
    https_blob_sink sink = {.bytes = out, .used = 0, .limit = sizeof out};
    core_str_t bad_utf8 = {.ptr = "\x80", .len = 1};
    core_str_t long_src = {.ptr = "abcde", .len = 5};
    CHECK_EQ_I64(test, https_encode_blob(OUTCALL_BLOB_ENC_JSON_STRING, bad_utf8, &sink), HTTPS_BLOB_INVALID_UTF8);
    CHECK_EQ_I64(test, https_encode_blob(OUTCALL_BLOB_ENC_JSON_STRING, long_src, &sink), HTTPS_BLOB_TOO_LONG);
}

static void t_base64_encodes_groups_with_padding(ctest_t *test) {
    unsigned char out[16];
    https_blob_sink sink = {.bytes = out, .used = 0, .limit = sizeof out};
    core_str_t source = {.ptr = "ab", .len = 2};
    CHECK_EQ_I64(test, https_encode_blob(OUTCALL_BLOB_ENC_BASE64, source, &sink), HTTPS_BLOB_OK);
    CHECK_EQ_U64(test, sink.used, 4);
    CHECK(test, memcmp(out, "YWI=", 4) == 0);
}

static void t_urlencoded_keeps_unreserved_and_escapes_rest(ctest_t *test) {
    unsigned char out[16];
    https_blob_sink sink = {.bytes = out, .used = 0, .limit = sizeof out};
    core_str_t source = {.ptr = "aZ-._~ /", .len = 8};
    CHECK_EQ_I64(test, https_encode_blob(OUTCALL_BLOB_ENC_URLENCODED, source, &sink), HTTPS_BLOB_OK);
    CHECK_EQ_U64(test, sink.used, 12);
    CHECK(test, memcmp(out, "aZ-._~%20%2F", 12) == 0);
}

static void t_blobs_valid_checks_count_order_and_path_limit(ctest_t *test) {
    static outcall_request_blobs fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.path_bytes = 4;
    fixed.body_bytes = 10;
    fixed.blob_count = 2;
    fixed.blob_encoding[0] = OUTCALL_BLOB_ENC_PATH_SEGMENT;
    fixed.blob_bytes[0] = 3;
    fixed.blob_place[0] = 2;
    fixed.blob_encoding[1] = OUTCALL_BLOB_ENC_BASE64;
    fixed.blob_place[1] = 5;
    CHECK(test, https_blobs_valid(&fixed));
    fixed.blob_encoding[1] = OUTCALL_BLOB_ENC_PATH_SEGMENT;
    fixed.blob_bytes[1] = 3;
    CHECK(test, !https_blobs_valid(&fixed));
}

static void t_path_segment_ok_rejects_dots_and_reserved_bytes(ctest_t *test) {
    CHECK(test, https_blob_path_segment_ok(core_str_from_cstr("id_1-2.a~Z")));
    CHECK(test, !https_blob_path_segment_ok(core_str_from_cstr(".")));
    CHECK(test, !https_blob_path_segment_ok(core_str_from_cstr("..")));
    CHECK(test, !https_blob_path_segment_ok(core_str_from_cstr("a/b")));
}

CTEST_SUITE("https_blobenc",
            {"json_string_escapes_quotes_slash_and_control_bytes", t_json_string_escapes_quotes_slash_and_control_bytes},
            {"json_string_rejects_invalid_utf8_and_short_sink", t_json_string_rejects_invalid_utf8_and_short_sink},
            {"base64_encodes_groups_with_padding", t_base64_encodes_groups_with_padding},
            {"urlencoded_keeps_unreserved_and_escapes_rest", t_urlencoded_keeps_unreserved_and_escapes_rest},
            {"blobs_valid_checks_count_order_and_path_limit", t_blobs_valid_checks_count_order_and_path_limit},
            {"path_segment_ok_rejects_dots_and_reserved_bytes", t_path_segment_ok_rejects_dots_and_reserved_bytes})
