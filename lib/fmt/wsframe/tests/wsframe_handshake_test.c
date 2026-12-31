#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/wsframe/wsframe.h"

static wsframe_request valid_request(void) {
    wsframe_request request = {
        .upgrade = core_str_from_cstr("websocket"),
        .connection = core_str_from_cstr("Upgrade"),
        .key = core_str_from_cstr("dGhlIHNhbXBsZSBub25jZQ=="),
        .version = core_str_from_cstr("13"),
        .origin = core_str_from_cstr("https://example.test"),
    };
    return request;
}

static core_str_t sample_origin(void) {
    return core_str_from_cstr("https://example.test");
}

static void t_rfc_example_produces_exact_101_reply(ctest_t *test) {
    static const char expected[] =
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n"
        "\r\n";
    wsframe_request request = valid_request();
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    CHECK_EQ_U64(test, sizeof expected - 1u, WSFRAME_HANDSHAKE_REPLY_BYTES);
    CHECK_EQ_MEM(test, reply, sizeof reply, expected, sizeof expected - 1u);
}

static void check_key_accept(ctest_t *test, const char *key, const char *accept) {
    wsframe_request request = valid_request();
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    request.key = core_str_from_cstr(key);
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    CHECK_EQ_MEM(test, reply + 97u, WSFRAME_ACCEPT_BASE64_BYTES, accept, WSFRAME_ACCEPT_BASE64_BYTES);
}

static void t_other_keys_produce_expected_accept(ctest_t *test) {
    check_key_accept(test, "AAAAAAAAAAAAAAAAAAAAAA==", "ICX+Yqv66kxgM0FcWaLWlFLwTAI=");
    check_key_accept(test, "/////////////////////w==", "XXpj4jYzLM2yUE0C7TIgMwTQh2g=");
}

static void t_upgrade_and_connection_lists_and_case(ctest_t *test) {
    wsframe_request request = valid_request();
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    request.upgrade = core_str_from_cstr(" WebSocket ");
    request.connection = core_str_from_cstr("keep-alive, Upgrade");
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    request.upgrade = core_str_from_cstr("other, WEBSOCKET");
    request.connection = core_str_from_cstr("close,\tupgrade , keep-alive");
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    request.connection = core_str_from_cstr(",UPGRADE,");
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
}

static void t_bad_upgrade_rejected(ctest_t *test) {
    static const char *const bad_values[] = {"", "http", "websocket2", "mywebsocket", "foo websocket", "websocket, bad/tok", ", ,"};
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    for (size_t index = 0u; index < sizeof bad_values / sizeof bad_values[0]; index++) {
        wsframe_request request = valid_request();
        request.upgrade = core_str_from_cstr(bad_values[index]);
        CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_BAD_UPGRADE);
    }
}

static void t_bad_connection_rejected(ctest_t *test) {
    static const char *const bad_values[] = {"", "keep-alive", "Upgraded", "keep-alive Upgrade", "Upgrade, bad tok", ", ,"};
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    for (size_t index = 0u; index < sizeof bad_values / sizeof bad_values[0]; index++) {
        wsframe_request request = valid_request();
        request.connection = core_str_from_cstr(bad_values[index]);
        CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_BAD_CONNECTION);
    }
}

static void t_bad_version_rejected(ctest_t *test) {
    static const char *const bad_values[] = {"", "12", "14", "8", "013", "13, 8", "13a"};
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    wsframe_request ok_request = valid_request();
    ok_request.version = core_str_from_cstr(" 13\t");
    CHECK_EQ_I64(test, wsframe_handshake(&ok_request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    for (size_t index = 0u; index < sizeof bad_values / sizeof bad_values[0]; index++) {
        wsframe_request request = valid_request();
        request.version = core_str_from_cstr(bad_values[index]);
        CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_BAD_VERSION);
    }
}

static void t_bad_key_rejected(ctest_t *test) {
    static const char *const bad_values[] = {
        "",
        "dGhlIHNhbXBsZSBub25jZQ=",
        "dGhlIHNhbXBsZSBub25jZQ===",
        "dGhlIHNhbXBsZSBub25jZQ=A",
        "dGhlIHNhbXBsZSBub25jZQAA",
        "dGhlIHNhbXBsZSBub25jZR==",
        "dGhlIHNhbXBsZSBub25jZB==",
        "dGhlIHNhbXBsZSBub25j-Q==",
        "dGhlIHNhbXBsZSBub25j_Q==",
        "dGhlIHNhbXBsZSBub25j Q=="
    };
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    for (size_t index = 0u; index < sizeof bad_values / sizeof bad_values[0]; index++) {
        wsframe_request request = valid_request();
        request.key = core_str_from_cstr(bad_values[index]);
        CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_BAD_KEY);
    }
}

static void t_canonical_key_trailing_bits_allowed(ctest_t *test) {
    static const char *const keys[] = {
        "AAAAAAAAAAAAAAAAAAAAAA==",
        "AAAAAAAAAAAAAAAAAAAAAQ==",
        "AAAAAAAAAAAAAAAAAAAAAg==",
        "AAAAAAAAAAAAAAAAAAAAAw=="
    };
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    for (size_t index = 0u; index < sizeof keys / sizeof keys[0]; index++) {
        wsframe_request request = valid_request();
        request.key = core_str_from_cstr(keys[index]);
        CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    }
}

static void t_origin_checked(ctest_t *test) {
    static const char *const bad_origins[] = {
        "",
        "http://example.test",
        "https://other.test",
        "https://example.test:443",
        "https://example.test/",
        "HTTPS://example.test"
    };
    uint8_t reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
    wsframe_request trimmed = valid_request();
    trimmed.origin = core_str_from_cstr(" https://example.test\t");
    CHECK_EQ_I64(test, wsframe_handshake(&trimmed, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_OK);
    CHECK_EQ_I64(test, wsframe_handshake(&trimmed, core_str_from_cstr(""), reply, sizeof reply), WSFRAME_HANDSHAKE_BAD_ORIGIN);
    for (size_t index = 0u; index < sizeof bad_origins / sizeof bad_origins[0]; index++) {
        wsframe_request request = valid_request();
        request.origin = core_str_from_cstr(bad_origins[index]);
        CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), reply, sizeof reply), WSFRAME_HANDSHAKE_BAD_ORIGIN);
    }
}

static uint8_t handshake_reply[WSFRAME_HANDSHAKE_REPLY_BYTES];
static uint8_t handshake_expected[WSFRAME_HANDSHAKE_REPLY_BYTES];

static void t_room_and_null_arguments(ctest_t *test) {
    wsframe_request request = valid_request();
    wsframe_request bad_ptr = valid_request();
    memset(handshake_reply, 0xA5, sizeof handshake_reply);
    memset(handshake_expected, 0xA5, sizeof handshake_expected);
    bad_ptr.key = (core_str_t){NULL, 4u};
    CHECK_EQ_I64(test, wsframe_handshake(NULL, sample_origin(), handshake_reply, sizeof handshake_reply), WSFRAME_HANDSHAKE_BAD_ARG);
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), NULL, sizeof handshake_reply), WSFRAME_HANDSHAKE_BAD_ARG);
    CHECK_EQ_I64(test, wsframe_handshake(&bad_ptr, sample_origin(), handshake_reply, sizeof handshake_reply), WSFRAME_HANDSHAKE_BAD_ARG);
    CHECK_EQ_I64(test, wsframe_handshake(&request, sample_origin(), handshake_reply, sizeof handshake_reply - 1u), WSFRAME_HANDSHAKE_NO_ROOM);
    CHECK_EQ_MEM(test, handshake_reply, sizeof handshake_reply, handshake_expected, sizeof handshake_expected);
}

CTEST_SUITE("wsframe_handshake",
            {"rfc_example_produces_exact_101_reply", t_rfc_example_produces_exact_101_reply},
            {"other_keys_produce_expected_accept", t_other_keys_produce_expected_accept},
            {"upgrade_and_connection_lists_and_case", t_upgrade_and_connection_lists_and_case},
            {"bad_upgrade_rejected", t_bad_upgrade_rejected},
            {"bad_connection_rejected", t_bad_connection_rejected},
            {"bad_version_rejected", t_bad_version_rejected},
            {"bad_key_rejected", t_bad_key_rejected},
            {"canonical_key_trailing_bits_allowed", t_canonical_key_trailing_bits_allowed},
            {"origin_checked", t_origin_checked},
            {"room_and_null_arguments", t_room_and_null_arguments})
