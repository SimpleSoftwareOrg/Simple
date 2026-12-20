#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/qmp/qmp.h"

static qmp_codec_scratch work;
static qmp_message parsed;
static char long_line_buf[700];

static void test_parse_greeting_with_version(ctest_t *test) {
    core_str_t line = core_str_from_cstr(
        "{\"QMP\":{\"version\":{\"qemu\":{\"micro\":2,\"minor\":1,\"major\":8},"
        "\"package\":\"fake\"},\"capabilities\":[\"oob\"]}}\r\n");
    CHECK_EQ_I64(test, qmp_parse_line(&work, line, &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_GREETING);
    CHECK(test, parsed.version.present);
    CHECK_EQ_U64(test, parsed.version.major, 8);
    CHECK_EQ_U64(test, parsed.version.minor, 1);
    CHECK_EQ_U64(test, parsed.version.micro, 2);
}

static void test_parse_greeting_without_version(ctest_t *test) {
    core_str_t line = core_str_from_cstr("{\"QMP\":{\"capabilities\":[]}}\n");
    CHECK_EQ_I64(test, qmp_parse_line(&work, line, &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_GREETING);
    CHECK(test, !parsed.version.present);
}

static void test_parse_return_reply(ctest_t *test) {
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"return\":{}}\n"), &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_RETURN);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"return\":[1,2,{\"ok\":true}],\"id\":\"r1\"}"),
                                      &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_RETURN);
}

static void test_parse_error_reply(ctest_t *test) {
    core_str_t line = core_str_from_cstr(
        "{\"error\":{\"class\":\"GenericError\",\"desc\":\"bad argument\"}}\n");
    CHECK_EQ_I64(test, qmp_parse_line(&work, line, &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_ERROR);
    CHECK_EQ_STR(test, parsed.error.error_class, "GenericError");
    CHECK_EQ_U64(test, parsed.error.class_len, 12);
    CHECK(test, !parsed.error.class_truncated);
    CHECK_EQ_STR(test, parsed.error.desc, "bad argument");
    CHECK_EQ_U64(test, parsed.error.desc_len, 12);
    CHECK(test, !parsed.error.desc_truncated);
}

static void test_parse_event_with_timestamp(ctest_t *test) {
    core_str_t line = core_str_from_cstr(
        "{\"timestamp\":{\"seconds\":1700000001,\"microseconds\":999999},"
        "\"event\":\"STOP\",\"data\":{\"reason\":\"paused\"}}\n");
    CHECK_EQ_I64(test, qmp_parse_line(&work, line, &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_EVENT);
    CHECK_EQ_STR(test, parsed.event.name, "STOP");
    CHECK_EQ_U64(test, parsed.event.name_len, 4);
    CHECK(test, !parsed.event.name_truncated);
    CHECK(test, parsed.event.stamp.present);
    CHECK_EQ_I64(test, parsed.event.stamp.seconds, 1700000001);
    CHECK_EQ_U64(test, parsed.event.stamp.microseconds, 999999);
}

static void test_parse_event_without_timestamp(ctest_t *test) {
    core_str_t line = core_str_from_cstr("{\"event\":\"RESET\"}\n");
    CHECK_EQ_I64(test, qmp_parse_line(&work, line, &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_EVENT);
    CHECK_EQ_STR(test, parsed.event.name, "RESET");
    CHECK(test, !parsed.event.stamp.present);
}

static void fill_json_error(char *buf, size_t desc_len) {
    static const char head[] = "{\"error\":{\"class\":\"Err\",\"desc\":\"";
    static const char tail[] = "\"}}\n";
    size_t head_len = sizeof head - 1u;
    memcpy(buf, head, head_len);
    memset(buf + head_len, 'd', desc_len);
    memcpy(buf + head_len + desc_len, tail, sizeof tail - 1u);
}

static void test_parse_error_desc_bounded_and_overlong(ctest_t *test) {
    fill_json_error(long_line_buf, 255);
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){long_line_buf, 32u + 255u + 4u}, &parsed), QMP_CODEC_OK);
    CHECK_EQ_U64(test, parsed.error.desc_len, 255);
    CHECK(test, !parsed.error.desc_truncated);
    fill_json_error(long_line_buf, 300);
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){long_line_buf, 32u + 300u + 4u}, &parsed), QMP_CODEC_OK);
    CHECK_EQ_U64(test, parsed.error.desc_len, 255);
    CHECK(test, parsed.error.desc_truncated);
    fill_json_error(long_line_buf, 600);
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){long_line_buf, 32u + 600u + 4u}, &parsed), QMP_CODEC_OK);
    CHECK_EQ_U64(test, parsed.error.desc_len, 0);
    CHECK(test, parsed.error.desc_truncated);
}

static void test_parse_utf8_truncation_boundary(ctest_t *test) {
    char line_buf[400];
    static const char head[] = "{\"error\":{\"class\":\"Err\",\"desc\":\"";
    static const char tail[] = "\"}}\n";
    size_t pos = sizeof head - 1u;
    memcpy(line_buf, head, pos);
    memset(line_buf + pos, 'a', 254);
    pos += 254u;
    line_buf[pos++] = (char)0xC3;
    line_buf[pos++] = (char)0xA9;
    memcpy(line_buf + pos, tail, sizeof tail - 1u);
    pos += sizeof tail - 1u;
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){line_buf, pos}, &parsed), QMP_CODEC_OK);
    CHECK_EQ_U64(test, parsed.error.desc_len, 254);
    CHECK(test, parsed.error.desc_truncated);
}

static void test_parse_rejects_malformed_and_ambiguous(ctest_t *test) {
    CHECK_EQ_I64(test, qmp_parse_line(NULL, core_str_from_cstr("{}"), &parsed), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{}"), NULL), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){NULL, 2}, &parsed), QMP_CODEC_ARG);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr(""), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("\n"), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("[]\n"), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{}\n"), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"return\":{},\"event\":\"STOP\"}"), &parsed),
                 QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"return\":{},\"return\":{}}"), &parsed),
                 QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"return\":{}\n}\n"), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"return\":{}} []"), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"error\":{\"class\":\"A\"}}"), &parsed),
                 QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"error\":{\"desc\":\"B\"}}"), &parsed),
                 QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"event\":\"\"}"), &parsed), QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, qmp_parse_line(&work, core_str_from_cstr("{\"event\":\"X\",\"timestamp\":{\"seconds\":1,"
                                                                "\"microseconds\":1000000}}"), &parsed),
                 QMP_CODEC_INVALID);
    CHECK_EQ_I64(test, parsed.kind, QMP_MSG_NONE);
}

static void test_parse_rejects_bad_utf8_and_depth(ctest_t *test) {
    static const unsigned char bad_utf8[] = {
        '{', '"', 'e', 'r', 'r', 'o', 'r', '"', ':', '{', '"', 'c', 'l', 'a', 's', 's', '"', ':', '"', 0xFF,
        '"', ',', '"', 'd', 'e', 's', 'c', '"', ':', '"', 'x', '"', '}', '}'};
    char line_utf8[sizeof bad_utf8];
    memcpy(line_utf8, bad_utf8, sizeof bad_utf8);
    char deep[44];
    memcpy(deep, "{\"return\":", 10);
    memset(deep + 10, '[', 16);
    memset(deep + 26, ']', 16);
    deep[42] = '}';
    deep[43] = '\n';
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){line_utf8, sizeof line_utf8}, &parsed), QMP_CODEC_UTF8);
    CHECK_EQ_I64(test, qmp_parse_line(&work, (core_str_t){deep, sizeof deep}, &parsed), QMP_CODEC_DEPTH);
}

static void test_parse_negative_and_bad_timestamp(ctest_t *test) {
    core_str_t neg_ok = core_str_from_cstr(
        "{\"event\":\"TICK\",\"timestamp\":{\"seconds\":-9223372036854775808,\"microseconds\":0}}\n");
    core_str_t neg_bad = core_str_from_cstr(
        "{\"event\":\"TICK\",\"timestamp\":{\"seconds\":-9223372036854775809,\"microseconds\":0}}\n");
    CHECK_EQ_I64(test, qmp_parse_line(&work, neg_ok, &parsed), QMP_CODEC_OK);
    CHECK_EQ_I64(test, parsed.event.stamp.seconds, INT64_MIN);
    CHECK_EQ_I64(test, qmp_parse_line(&work, neg_bad, &parsed), QMP_CODEC_INVALID);
}

CTEST_SUITE("qmp_parse",
            {"parse_greeting_with_version", test_parse_greeting_with_version},
            {"parse_greeting_without_version", test_parse_greeting_without_version},
            {"parse_return_reply", test_parse_return_reply},
            {"parse_error_reply", test_parse_error_reply},
            {"parse_event_with_timestamp", test_parse_event_with_timestamp},
            {"parse_event_without_timestamp", test_parse_event_without_timestamp},
            {"parse_error_desc_bounded_and_overlong", test_parse_error_desc_bounded_and_overlong},
            {"parse_utf8_truncation_boundary", test_parse_utf8_truncation_boundary},
            {"parse_rejects_malformed_and_ambiguous", test_parse_rejects_malformed_and_ambiguous},
            {"parse_rejects_bad_utf8_and_depth", test_parse_rejects_bad_utf8_and_depth},
            {"parse_negative_and_bad_timestamp", test_parse_negative_and_bad_timestamp})
