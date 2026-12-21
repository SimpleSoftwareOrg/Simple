#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "systems/desk/work/content_bind/content_bind.h"

static void t_cbind_decode_json_string_escapes(ctest_t *test) {
    static unsigned char work[CBIND_REPLY_WORK_BYTES];
    static const char quoted[] = "\"q\\\"b\\\\s\\n\\t\\u0041\\u00e9\\ud83d\\ude00\"";
    static const unsigned char expected[] = {'q', '"', 'b', '\\', 's', '\n', '\t', 'A', 0xC3u, 0xA9u, 0xF0u, 0x9Fu, 0x98u, 0x80u};
    static const char *const malformed[] = {
        "\"bad\\q\"", "\"bad\\u12\"", "\"bad\\uD83D\"", "\"bad\\uDE00\"", "\"open", "\"a\" x"
    };
    core_str_t decoded = {0};
    CHECK(test, cbind_decode_json_string(core_str_from_cstr(quoted), work, sizeof work, &decoded));
    CHECK_EQ_U64(test, decoded.len, sizeof expected);
    CHECK_EQ_MEM(test, decoded.ptr, decoded.len, expected, sizeof expected);
    for (size_t index = 0u; index < sizeof malformed / sizeof malformed[0]; index++) {
        CHECK(test, !cbind_decode_json_string(core_str_from_cstr(malformed[index]), work, sizeof work, &decoded));
    }
}

static void t_cbind_parse_reply_escapes_and_extras(ctest_t *test) {
    static unsigned char work[CBIND_REPLY_WORK_BYTES];
    static const char body[] =
        "{\"jsonrpc\":\"2.0\",\"id\":\"abc\",\"result\":{\"content\":[{\"type\":\"text\","
        "\"text\":\"q\\\"b\\\\s\\n\\t\\u0041\\u00e9\\ud83d\\ude00\",\"x\":1},{\"type\":\"text\","
        "\"text\":\"ignored\"}],\"isError\":false,\"resultType\":\"complete\",\"structuredContent\":{}},"
        "\"extra\":true}";
    static const unsigned char expected[] = {'q', '"', 'b', '\\', 's', '\n', '\t', 'A', 0xC3u, 0xA9u, 0xF0u, 0x9Fu, 0x98u, 0x80u};
    cbind_reply_parsed parsed = {0};
    CHECK(test, cbind_parse_reply(core_str_from_cstr(body), work, sizeof work, &parsed));
    CHECK_EQ_U64(test, parsed.is_error, 0u);
    CHECK_EQ_U64(test, parsed.text.len, sizeof expected);
    CHECK_EQ_MEM(test, parsed.text.ptr, parsed.text.len, expected, sizeof expected);
}

static void t_cbind_parse_reply_rejects_bad_envelopes(ctest_t *test) {
    static unsigned char work[CBIND_REPLY_WORK_BYTES];
    static const char *const bodies[] = {
        "", "{", "{\"jsonrpc\":\"1.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"image\",\"text\":\"x\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":7}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":\"no\"}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\",\"text\":\"y\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"error\":{\"code\":-32000,\"message\":\"no\"}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}]}} trailing",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"bad\\q\"}]}}",
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":{\"type\":\"text\",\"text\":\"x\"}}}"
    };
    cbind_reply_parsed parsed;
    for (size_t index = 0u; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, !cbind_parse_reply(core_str_from_cstr(bodies[index]), work, sizeof work, &parsed));
    }
}

static void t_cbind_parse_reply_bound_and_over_bound(ctest_t *test) {
    static char padded[CBIND_REPLY_BODY_MAX + 1];
    static unsigned char work[CBIND_REPLY_WORK_BYTES];
    static const char valid[] =
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"x\"}],\"isError\":false}}";
    cbind_reply_parsed parsed;
    size_t valid_len = sizeof valid - 1u;
    memset(padded, ' ', sizeof padded);
    memcpy(padded, valid, valid_len);
    CHECK(test, cbind_parse_reply((core_str_t){padded, CBIND_REPLY_BODY_MAX}, work, sizeof work, &parsed));
    CHECK_EQ_U64(test, parsed.text.len, 1u);
    CHECK(test, !cbind_parse_reply((core_str_t){padded, CBIND_REPLY_BODY_MAX + 1u}, work, sizeof work, &parsed));
}

CTEST_SUITE("content_bind_reply",
            {"cbind_decode_json_string_escapes", t_cbind_decode_json_string_escapes},
            {"cbind_parse_reply_escapes_and_extras", t_cbind_parse_reply_escapes_and_extras},
            {"cbind_parse_reply_rejects_bad_envelopes", t_cbind_parse_reply_rejects_bad_envelopes},
            {"cbind_parse_reply_bound_and_over_bound", t_cbind_parse_reply_bound_and_over_bound})
