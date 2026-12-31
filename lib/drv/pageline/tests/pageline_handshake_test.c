#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageline/tests/pageline_kit.h"

enum { HEAD_LIMIT = 8192, HEAD_ROOM = 9000 };

static uint32_t ask_status(const pageline_kit_ask *ask) {
    pageline_kit_client *client = pageline_kit_send(ask);
    pageline_kit_turns(2);
    return pageline_kit_status(client);
}

static size_t padded_head(char *head, size_t wanted) {
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    size_t len;
    ask.extra = "X-Pad: ";
    len = pageline_kit_write_ask(&ask, head, HEAD_ROOM);
    if (len < 4u || wanted < len) return 0;
    memset(head + len - 2u, 'a', wanted - len);
    memcpy(head + wanted - 4u, "\r\n\r\n", 4u);
    return wanted;
}

static void t_valid_upgrade_and_extensions_open(ctest_t *test) {
    static const unsigned char empty_head[WEBHEAD_BYTES_MAX];
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    ask.extra = "Sec-WebSocket-Extensions: permessage-deflate\r\n";
    client = pageline_kit_send(&ask);
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_status(client), 101);
    CHECK(test, pageline_kit_output_contains(client, "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n"));
    CHECK(test, memcmp(pageline_kit_driver.head_buf, empty_head, sizeof empty_head) == 0);
    CHECK_EQ_U64(test, pageline_kit_driver.head_owner, PAGELINE_LINES);
}

static void t_only_get_live_is_accepted(ctest_t *test) {
    static const char *const bad_targets[] = {"/", "/live/", "/live?mark=1", "/look"};
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    CHECK(test, pageline_kit_start());
    for (size_t index = 0; index < sizeof bad_targets / sizeof bad_targets[0]; index++) {
        ask.target = bad_targets[index];
        CHECK_EQ_U64(test, ask_status(&ask), 404);
    }
    ask = pageline_kit_upgrade("page01");
    ask.method = "POST";
    ask.fetch_site = "same-origin";
    CHECK_EQ_U64(test, ask_status(&ask), 405);
    ask = pageline_kit_upgrade("page01");
    ask.extra = "Content-Length: 0\r\n";
    CHECK_EQ_U64(test, ask_status(&ask), 400);
}

static void t_signin_and_origin_rules_hold(ctest_t *test) {
    pageline_kit_ask ask = pageline_kit_upgrade(NULL);
    CHECK(test, pageline_kit_start());
    CHECK_EQ_U64(test, ask_status(&ask), 401);
    ask = pageline_kit_upgrade("caller01");
    CHECK_EQ_U64(test, ask_status(&ask), 401);
    ask = pageline_kit_upgrade("page01");
    ask.origin = "https://other.example.org";
    CHECK_EQ_U64(test, ask_status(&ask), 403);
    ask = pageline_kit_upgrade("page01");
    ask.origin = NULL;
    CHECK_EQ_U64(test, ask_status(&ask), 403);
    ask = pageline_kit_upgrade("page01");
    ask.host = "other.example.org";
    CHECK_EQ_U64(test, ask_status(&ask), 403);
    ask = pageline_kit_upgrade("page01");
    ask.fetch_site = "cross-site";
    CHECK_EQ_U64(test, ask_status(&ask), 403);
    ask = pageline_kit_upgrade("page01");
    ask.fetch_site = "same-origin";
    CHECK_EQ_U64(test, ask_status(&ask), 101);
}

static void t_bad_ws_headers_and_duplicates_are_refused(ctest_t *test) {
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    CHECK(test, pageline_kit_start());
    ask.upgrade = "h2c";
    CHECK_EQ_U64(test, ask_status(&ask), 400);
    ask = pageline_kit_upgrade("page01");
    ask.version = "12";
    CHECK_EQ_U64(test, ask_status(&ask), 400);
    ask = pageline_kit_upgrade("page01");
    ask.key = "not-a-key";
    CHECK_EQ_U64(test, ask_status(&ask), 400);
    ask = pageline_kit_upgrade("page01");
    ask.extra = "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n";
    CHECK_EQ_U64(test, ask_status(&ask), 400);
    ask = pageline_kit_upgrade("page01");
    ask.extra = "Host: pages.example.org\r\n";
    CHECK_EQ_U64(test, ask_status(&ask), 403);
}

static void t_unavailable_without_keys_or_wall_and_silent_without_a_host(ctest_t *test) {
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    CHECK(test, pageline_kit_start());
    pageline_kit_keys.age_s = EDGETOKEN_KEYS_MAX_AGE_S;
    CHECK_EQ_U64(test, ask_status(&ask), 503);
    pageline_kit_keys.age_s = 0;
    pageline_kit_wall_known = false;
    CHECK_EQ_U64(test, ask_status(&ask), 503);
    pageline_kit_wall_known = true;
    pageline_kit_state.default_standing = PAGELINE_LEFT;
    CHECK_EQ_U64(test, ask_status(&ask), 403);
    pageline_kit_state.default_standing = PAGELINE_KNOWN;
    evhost_close(&pageline_kit_host);
    CHECK_EQ_U64(test, ask_status(&ask), 0);
}

static void t_head_size_limit_and_refused_stranger(ctest_t *test) {
    static char head[HEAD_ROOM];
    pageline_kit_ask ask = pageline_kit_upgrade(NULL);
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_connect(head, padded_head(head, HEAD_LIMIT));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_status(client), 101);
    client = pageline_kit_connect(head, padded_head(head, HEAD_LIMIT + 1u));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_status(client), 431);
    CHECK(test, client->closed);
    client = pageline_kit_send(&ask);
    client->window = 0;
    pageline_kit_turns(1);
    CHECK(test, client->closed);
}

static void t_head_and_greeting_timeouts_exact(ctest_t *test) {
    pageline_kit_client *head_client;
    pageline_kit_client *ws_client;
    CHECK(test, pageline_kit_start());
    head_client = pageline_kit_connect("GET /li", 7u);
    pageline_kit_turns(1);
    pageline_kit_wait(PAGELINE_HEAD_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !head_client->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, head_client->closed);
    ws_client = pageline_kit_open("page01");
    pageline_kit_wait(PAGELINE_GREETING_MS - 1u);
    pageline_kit_turns(1);
    CHECK(test, !ws_client->closed);
    pageline_kit_wait(1u);
    pageline_kit_turns(1);
    CHECK(test, ws_client->closed);
}

static void t_pipelined_upgrade_and_greeting_succeed(ctest_t *test) {
    static const char hello[] = "{\"v\":1,\"hello\":{\"mark\":\"1\",\"held\":[]}}";
    static char request[4096];
    static unsigned char frame[128];
    pageline_kit_ask ask = pageline_kit_upgrade("page01");
    size_t req_len = pageline_kit_write_ask(&ask, request, sizeof request);
    size_t frame_len = pageline_kit_build_frame(1u, hello, sizeof hello - 1u, (pageline_kit_buf){frame, sizeof frame});
    pageline_kit_client *client;
    CHECK(test, pageline_kit_start());
    client = pageline_kit_connect(request, req_len);
    CHECK(test, pageline_kit_feed(client, frame, frame_len));
    pageline_kit_turns(2);
    CHECK_EQ_U64(test, pageline_kit_status(client), 101);
    CHECK(test, pageline_kit_output_contains(client, "\"hello\":{\"v\":1,\"mark\":\"1\",\"every\":20}"));
}

CTEST_SUITE("pageline_handshake",
            {"valid_upgrade_and_extensions_open", t_valid_upgrade_and_extensions_open},
            {"only_get_live_is_accepted", t_only_get_live_is_accepted},
            {"signin_and_origin_rules_hold", t_signin_and_origin_rules_hold},
            {"bad_ws_headers_and_duplicates_are_refused", t_bad_ws_headers_and_duplicates_are_refused},
            {"unavailable_without_keys_or_wall_and_silent_without_a_host", t_unavailable_without_keys_or_wall_and_silent_without_a_host},
            {"head_size_limit_and_refused_stranger", t_head_size_limit_and_refused_stranger},
            {"head_and_greeting_timeouts_exact", t_head_and_greeting_timeouts_exact},
            {"pipelined_upgrade_and_greeting_succeed", t_pipelined_upgrade_and_greeting_succeed})
