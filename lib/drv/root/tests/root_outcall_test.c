#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/root/tests/root_call.h"
#include "lib/io/httpsx/httpsx.h"

enum {
    ROOT_CALL_TEST_TURNS = 4,
    ROOT_CALL_TEST_TEXT_MAX = 512,
    ROOT_CALL_TEST_BODY_MAX = 1024,
    ROOT_CALL_TEST_HEAD_MAX = 2048
};

typedef struct root_call_test_seen {
    uint32_t exchanges;
    char answer[ROOT_CALL_TEST_TEXT_MAX];
    size_t answer_len;
    char method[32];
    size_t method_len;
    char host[260];
    size_t host_len;
    char path[ROOT_CALL_TEST_TEXT_MAX];
    size_t path_len;
    char type[ROOT_CALL_TEST_TEXT_MAX];
    size_t type_len;
    char authorization[ROOT_CALL_TEST_TEXT_MAX];
    size_t authorization_len;
    char body[ROOT_CALL_TEST_BODY_MAX];
    size_t body_len;
    char header_names[HTTPS_HEADERS][128];
    size_t header_name_len[HTTPS_HEADERS];
    char header_values[HTTPS_HEADERS][256];
    size_t header_value_len[HTTPS_HEADERS];
    uint8_t header_count;
} root_call_test_seen;

static const char ROOT_CALL_CREDENTIALS[] =
    "ACCESS_ISSUER=https://issuer.example\n"
    "ACCESS_AUDIENCE=demo-audience\n"
    "ACCESS_MODE=enforce\n"
    "ALPHA_TOKEN=fake-header-token-1234\n"
    "ALPHA_TOKEN_HOSTS=tls.test.invalid\n";

static const char ROOT_CALL_HEADER_WIRE[] =
    "GET /v1/items HTTP/1.1\r\nHost: tls.test.invalid\r\nX-One: literal-value\r\n"
    "X-Token: fake-header-token-1234\r\nAccept: application/json\r\n"
    "User-Agent: simple-club/0.2\r\nConnection: close\r\n\r\n";

static const char ROOT_CALL_PLAIN_WIRE[] =
    "GET /v1/items HTTP/1.1\r\nHost: tls.test.invalid\r\nAccept: application/json\r\n"
    "User-Agent: simple-club/0.2\r\nConnection: close\r\n\r\n";

static const char ROOT_CALL_BLOB_HEAD_WIRE[] =
    "POST /v1/blob HTTP/1.1\r\nHost: tls.test.invalid\r\nContent-Type: application/json\r\n"
    "Content-Length: 15\r\nAccept: application/json\r\nUser-Agent: simple-club/0.2\r\n"
    "Connection: close\r\n\r\n";

static const char ROOT_CALL_BLOB_BODY[] = "{\"blob\":\"a\\\"b\"}";

static const char ROOT_CALL_ECHO_BODY[] = "{\"echo\":\"fake-header-token-1234\"}";

static const char ROOT_CALL_PATH_WIRE[] =
    "PUT /v4/shop/reviews/member-9Qz/reply HTTP/1.1\r\nHost: tls.test.invalid\r\n"
    "Content-Type: application/json\r\nAccept: application/json\r\n"
    "User-Agent: simple-club/0.2\r\nConnection: close\r\n\r\n";

static root_call_test_seen root_call_test_seen_state;

static void root_call_test_save(char *dest, size_t capacity, core_str_t source, size_t *length) {
    size_t kept = source.len < capacity ? source.len : capacity;
    if (source.ptr != NULL && kept > 0u) memcpy(dest, source.ptr, kept);
    *length = kept;
}

static https_outcome root_call_test_exchange(void *context, const root_asked *asked) {
    const https_exchange *exchange = asked->exchange;
    https_reply *reply = asked->reply;
    const https_wire *wire = exchange->wire;
    root_call_test_seen *seen = &root_call_test_seen_state;
    size_t body_len = seen->answer_len < exchange->capacity ? seen->answer_len : exchange->capacity;
    (void)context;
    seen->exchanges++;
    root_call_test_save(seen->method, sizeof seen->method, wire->method, &seen->method_len);
    root_call_test_save(seen->host, sizeof seen->host, wire->host, &seen->host_len);
    root_call_test_save(seen->path, sizeof seen->path, wire->path, &seen->path_len);
    root_call_test_save(seen->type, sizeof seen->type, wire->content_type, &seen->type_len);
    root_call_test_save(seen->authorization, sizeof seen->authorization, wire->authorization,
                        &seen->authorization_len);
    root_call_test_save(seen->body, sizeof seen->body, wire->body, &seen->body_len);
    seen->header_count = wire->header_count <= HTTPS_HEADERS ? wire->header_count : HTTPS_HEADERS;
    for (uint8_t index = 0u; index < seen->header_count; index++) {
        root_call_test_save(seen->header_names[index], sizeof seen->header_names[index],
                            wire->header_names[index], &seen->header_name_len[index]);
        root_call_test_save(seen->header_values[index], sizeof seen->header_values[index],
                            wire->header_values[index], &seen->header_value_len[index]);
    }
    if (body_len > 0u) memcpy(exchange->answer, seen->answer, body_len);
    reply->exchanged = 1;
    reply->status = 200;
    reply->body_len = body_len;
    return HTTPS_ANSWERED;
}

static bool root_call_test_start(root_call_mode mode, const char *answer) {
    root_call_reset(mode);
    memset(&root_call_test_seen_state, 0, sizeof root_call_test_seen_state);
    root_call_test_seen_state.answer_len = strlen(answer);
    memcpy(root_call_test_seen_state.answer, answer, root_call_test_seen_state.answer_len);
    fx_world.transport = (root_exchanger){.context = NULL, .exchange = root_call_test_exchange};
    return fx_write_credentials(ROOT_CALL_CREDENTIALS);
}

static core_str_t root_call_test_build_head(void) {
    static char storage[ROOT_CALL_TEST_HEAD_MAX];
    static core_buf_t out;
    static httpsx_request_t request;
    static httpsx_extra_t extra;
    root_call_test_seen *seen = &root_call_test_seen_state;
    memset(&request, 0, sizeof request);
    memset(&extra, 0, sizeof extra);
    request.method = (core_str_t){seen->method, seen->method_len};
    request.host = (core_str_t){seen->host, seen->host_len};
    request.path = (core_str_t){seen->path, seen->path_len};
    request.content_type = (core_str_t){seen->type, seen->type_len};
    request.authorization = (core_str_t){seen->authorization, seen->authorization_len};
    request.body = (core_str_t){seen->body, seen->body_len};
    extra.count = seen->header_count;
    for (uint8_t index = 0u; index < seen->header_count; index++) {
        extra.headers[index].name = (core_str_t){seen->header_names[index], seen->header_name_len[index]};
        extra.headers[index].value = (core_str_t){seen->header_values[index], seen->header_value_len[index]};
    }
    if (!core_buf_init(&out, storage, sizeof storage)) return (core_str_t){NULL, 0};
    if (!httpsx_request_build(&out, &request, &extra, core_str_from_cstr("simple-club/0.2"))) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static void root_call_test_head_is(ctest_t *test, const char *expected) {
    core_str_t head = root_call_test_build_head();
    CHECK_EQ_U64(test, head.len, strlen(expected));
    CHECK_EQ_MEM(test, head.ptr, head.len, expected, strlen(expected));
}

static void t_header_request_reaches_far_side(ctest_t *test) {
    const root_call_book *book;
    CHECK(test, root_call_test_start(ROOT_CALL_HEADERS, "{}"));
    CHECK_EQ_I64(test, fx_serve(ROOT_CALL_TEST_TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, root_call_test_seen_state.exchanges, 1);
    CHECK_EQ_U64(test, root_call_test_seen_state.header_count, 2);
    root_call_test_head_is(test, ROOT_CALL_HEADER_WIRE);
    book = root_call_book_get();
    CHECK_EQ_U64(test, book->header_answers, 1);
    CHECK_EQ_U64(test, book->plain_answers, 0);
    CHECK_EQ_U64(test, book->blob_answers, 0);
    CHECK_EQ_U64(test, book->last.outcome, HTTPS_ANSWERED);
    CHECK_EQ_U64(test, book->last.go_seq, 2);
}

static void t_blob_body_part_reaches_far_side_encoded(ctest_t *test) {
    const root_call_book *book;
    root_call_test_seen *seen = &root_call_test_seen_state;
    CHECK(test, root_call_test_start(ROOT_CALL_BLOBS, "{}"));
    CHECK(test, root_call_seed_blob());
    CHECK_EQ_I64(test, fx_serve(ROOT_CALL_TEST_TURNS), ROOT_EXIT_OK);
    root_call_test_head_is(test, ROOT_CALL_BLOB_HEAD_WIRE);
    CHECK_EQ_U64(test, seen->body_len, strlen(ROOT_CALL_BLOB_BODY));
    CHECK_EQ_MEM(test, seen->body, seen->body_len, ROOT_CALL_BLOB_BODY, strlen(ROOT_CALL_BLOB_BODY));
    book = root_call_book_get();
    CHECK_EQ_U64(test, book->blob_answers, 1);
    CHECK_EQ_U64(test, book->last.outcome, HTTPS_ANSWERED);
    CHECK_EQ_U64(test, book->last.go_seq, 3);
    CHECK(test, fx_memory.calls.config.blobs == &fx_memory.stores);
    CHECK(test, fx_memory.stores.ready);
}

static void t_path_blob_segment_reaches_far_side(ctest_t *test) {
    const root_call_book *book;
    root_call_test_seen *seen = &root_call_test_seen_state;
    static const char expected_path[] = "/v4/shop/reviews/member-9Qz/reply";
    CHECK(test, root_call_test_start(ROOT_CALL_PATH_SEGMENT, "{}"));
    CHECK(test, root_call_seed_path_blob());
    CHECK_EQ_I64(test, fx_serve(ROOT_CALL_TEST_TURNS), ROOT_EXIT_OK);
    root_call_test_head_is(test, ROOT_CALL_PATH_WIRE);
    CHECK_EQ_U64(test, seen->exchanges, 1);
    CHECK_EQ_U64(test, seen->path_len, strlen(expected_path));
    CHECK_EQ_MEM(test, seen->path, seen->path_len, expected_path, strlen(expected_path));
    book = root_call_book_get();
    CHECK_EQ_U64(test, book->blob_answers, 1);
    CHECK_EQ_U64(test, book->last.outcome, HTTPS_ANSWERED);
    CHECK_EQ_U64(test, book->last.go_seq, 4);
}

static void t_existing_call_bytes_are_unchanged(ctest_t *test) {
    const root_call_book *book;
    CHECK(test, root_call_test_start(ROOT_CALL_PLAIN, "{}"));
    CHECK_EQ_I64(test, fx_serve(ROOT_CALL_TEST_TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, root_call_test_seen_state.header_count, 0);
    root_call_test_head_is(test, ROOT_CALL_PLAIN_WIRE);
    book = root_call_book_get();
    CHECK_EQ_U64(test, book->plain_answers, 1);
    CHECK_EQ_U64(test, book->last.outcome, HTTPS_ANSWERED);
    CHECK_EQ_U64(test, book->last.go_seq, 1);
}

static void t_wiring_adds_pairs_when_catalog_has_them(ctest_t *test) {
    const https_kinds *row;
    CHECK(test, root_call_test_start(ROOT_CALL_PLAIN, "{}"));
    CHECK_EQ_I64(test, fx_serve(ROOT_CALL_TEST_TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.wiring.call_count, 1);
    CHECK_EQ_U64(test, fx_memory.wiring.store_count, 1);
    CHECK(test, fx_memory.wiring.stores[0].stored_only);
    CHECK_EQ_U64(test, fx_memory.wiring.binding_count, 3);
    row = &fx_memory.wiring.calls[0];
    CHECK_EQ_U64(test, row->answered_kind, ROOT_CALL_ANSWERED);
    CHECK_EQ_U64(test, row->blob_request_kind, ROOT_CALL_BLOB_REQUEST);
    CHECK_EQ_U64(test, row->blob_answered_kind, ROOT_CALL_BLOB_ANSWERED);
    CHECK_EQ_U64(test, row->header_request_kind, ROOT_CALL_HEADER_REQUEST);
    CHECK_EQ_U64(test, row->header_answered_kind, ROOT_CALL_HEADER_ANSWERED);
    CHECK_EQ_U64(test, fx_memory.calls.config.kind_count, 1);
    CHECK(test, fx_memory.calls.config.blobs == &fx_memory.stores);
    CHECK(test, fx_memory.stores.ready);
}

static void t_catalog_without_kinds_wires_none(ctest_t *test) {
    char expected[96];
    uint16_t kind = EV_SCOPE_KINDS + 13u;
    root_fx_reset();
    CHECK_EQ_I64(test, fx_serve(2), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_memory.wiring.calls[0].blob_request_kind, 0);
    CHECK_EQ_U64(test, fx_memory.wiring.calls[0].blob_answered_kind, 0);
    CHECK_EQ_U64(test, fx_memory.wiring.calls[0].header_request_kind, 0);
    CHECK_EQ_U64(test, fx_memory.wiring.calls[0].header_answered_kind, 0);
    CHECK_EQ_U64(test, fx_memory.wiring.binding_count, 5);
    root_fx_reset();
    fx_bindings[fx_config.binding_count++] =
        (root_binding){.system = FX_FRONT, .kind = kind, .reply = (uint16_t)(kind + 1u),
                       .driver = ROOT_DRIVER_HTTPS};
    CHECK_EQ_I64(test, fx_serve(8), ROOT_EXIT_FAILED);
    CHECK(test, snprintf(expected, sizeof expected, "demo: the binding %u %u does not fit the application",
                         FX_FRONT, kind) > 0);
    CHECK(test, fx_said_error(expected));
    CHECK(test, !fx_said("serving"));
}

static void t_header_secret_echo_is_refused(ctest_t *test) {
    static char answer[ROOT_CALL_TEST_TEXT_MAX];
    const root_call_book *book;
    (void)snprintf(answer, sizeof answer, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\n\r\n%s",
                   strlen(ROOT_CALL_ECHO_BODY), ROOT_CALL_ECHO_BODY);
    CHECK(test, root_call_test_start(ROOT_CALL_HEADERS, answer));
    CHECK_EQ_I64(test, fx_serve(ROOT_CALL_TEST_TURNS), ROOT_EXIT_OK);
    root_call_test_head_is(test, ROOT_CALL_HEADER_WIRE);
    book = root_call_book_get();
    CHECK_EQ_U64(test, book->header_answers, 1);
    CHECK_EQ_U64(test, book->last.outcome, HTTPS_BAD_ANSWER);
    CHECK_EQ_U64(test, book->last.exchanged, 1);
    CHECK_EQ_U64(test, book->last.body_bytes, 0);
    CHECK_EQ_U64(test, book->last.in_blob, 0);
}

CTEST_SUITE("root_outcall",
            {"header_request_reaches_far_side", t_header_request_reaches_far_side},
            {"blob_body_part_reaches_far_side_encoded", t_blob_body_part_reaches_far_side_encoded},
            {"path_blob_segment_reaches_far_side", t_path_blob_segment_reaches_far_side},
            {"existing_call_bytes_are_unchanged", t_existing_call_bytes_are_unchanged},
            {"wiring_adds_pairs_when_catalog_has_them", t_wiring_adds_pairs_when_catalog_has_them},
            {"catalog_without_kinds_wires_none", t_catalog_without_kinds_wires_none},
            {"header_secret_echo_is_refused", t_header_secret_echo_is_refused})
