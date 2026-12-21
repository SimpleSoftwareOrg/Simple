#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/hookserve/tests/fixture.h"

enum {
    HOOKSERVE_STREAM_FUZZ_MAX_CONNECTIONS = 4,
    HOOKSERVE_STREAM_FUZZ_MIN_CHUNK = 16,
    HOOKSERVE_STREAM_FUZZ_CHUNK_SPAN = 240,
    HOOKSERVE_STREAM_FUZZ_STEP_MS = 25,
    HOOKSERVE_STREAM_FUZZ_MAX_STEPS = 320,
    HOOKSERVE_STREAM_FUZZ_CLOSE_ROUNDS = 4,
    HOOKSERVE_STREAM_FUZZ_CLOSE_WAIT_MS = 30001
};

typedef struct hookserve_stream_fuzz_conn_t {
    const uint8_t *bytes;
    size_t length;
    size_t sent;
    size_t chunk;
} hookserve_stream_fuzz_conn_t;

typedef struct hookserve_stream_fuzz_run_t {
    hookserve_stream_fuzz_conn_t conn[HOOKSERVE_STREAM_FUZZ_MAX_CONNECTIONS];
    fixture_client_t *client[HOOKSERVE_STREAM_FUZZ_MAX_CONNECTIONS];
    uint32_t count;
    uint32_t cursor;
} hookserve_stream_fuzz_run_t;

typedef struct hookserve_stream_fuzz_accept_t {
    bool valid;
    const uint8_t *body;
    size_t length;
    uint8_t hash[IO_HASH_BYTES];
    uint8_t product;
} hookserve_stream_fuzz_accept_t;

typedef struct hookserve_stream_fuzz_accepts_t {
    hookserve_stream_fuzz_accept_t row[HOOKSERVE_STREAM_FUZZ_MAX_CONNECTIONS];
} hookserve_stream_fuzz_accepts_t;

static hookserve_stream_fuzz_run_t hookserve_stream_fuzz_state;
static hookserve_stream_fuzz_accepts_t hookserve_stream_fuzz_accepts_state;
static hookserve_counters_t hookserve_stream_fuzz_previous;

static void hookserve_stream_fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t hookserve_stream_fuzz_byte(const uint8_t *data, size_t size, size_t index) {
    if (data == NULL || index >= size) return 0;
    return data[index];
}

static bool hookserve_stream_fuzz_tally_held(const hookserve_tally_t *before, const hookserve_tally_t *after) {
    if (before->accepted > after->accepted) return false;
    if (before->handshake > after->handshake) return false;
    if (before->not_found > after->not_found) return false;
    if (before->forbidden > after->forbidden) return false;
    if (before->too_large > after->too_large) return false;
    if (before->limited > after->limited) return false;
    return before->timeout <= after->timeout;
}

static bool hookserve_stream_fuzz_hooks_held(const hooks_counters_t *before, const hooks_counters_t *after) {
    if (before->bad_request > after->bad_request) return false;
    if (before->not_found > after->not_found) return false;
    if (before->too_large > after->too_large) return false;
    if (before->forbidden > after->forbidden) return false;
    if (before->internal > after->internal) return false;
    if (before->accepted > after->accepted) return false;
    return before->handshake <= after->handshake;
}

static bool hookserve_stream_fuzz_counters_held(const hookserve_counters_t *before,
                                                const hookserve_counters_t *after) {
    if (!hookserve_stream_fuzz_hooks_held(&before->hooks, &after->hooks)) return false;
    if (!hookserve_stream_fuzz_tally_held(&before->product[0], &after->product[0])) return false;
    if (!hookserve_stream_fuzz_tally_held(&before->product[1], &after->product[1])) return false;
    return before->timeout_unrouted <= after->timeout_unrouted;
}

static void hookserve_stream_fuzz_hold_counters(hookserve_counters_t *previous) {
    hookserve_stream_fuzz_require(hookserve_stream_fuzz_counters_held(previous, &fixture_driver.counters));
    *previous = fixture_driver.counters;
}

static void hookserve_stream_fuzz_turn(hookserve_counters_t *previous) {
    hookserve_test_turn();
    hookserve_stream_fuzz_require(hookserve_test_run());
    hookserve_stream_fuzz_hold_counters(previous);
}

static void hookserve_stream_fuzz_open(hookserve_stream_fuzz_run_t *run, uint32_t index) {
    run->client[index] = hookserve_test_connect(NULL, 0);
    hookserve_stream_fuzz_require(run->client[index] != NULL);
}

static void hookserve_stream_fuzz_prepare(const uint8_t *data, size_t size, hookserve_stream_fuzz_run_t *run) {
    size_t header;
    size_t payload;
    size_t base;
    size_t extra;
    size_t offset = 0;
    uint32_t count = 1u + (uint32_t)hookserve_stream_fuzz_byte(data, size, 0) % 4u;
    run->count = count;
    header = 1u + (size_t)count;
    payload = size > header ? size - header : 0;
    base = payload / (size_t)count;
    extra = payload % (size_t)count;
    for (uint32_t index = 0; index < count; index++) {
        size_t length = base + (index < extra ? 1u : 0u);
        hookserve_stream_fuzz_conn_t *conn = &run->conn[index];
        conn->length = length;
        conn->sent = 0;
        conn->chunk = HOOKSERVE_STREAM_FUZZ_MIN_CHUNK +
                      (size_t)hookserve_stream_fuzz_byte(data, size, 1u + index) %
                          HOOKSERVE_STREAM_FUZZ_CHUNK_SPAN;
        conn->bytes = data == NULL || length == 0 ? NULL : data + header + offset;
        hookserve_stream_fuzz_open(run, index);
        offset += length;
    }
    run->cursor = 0;
}

static bool hookserve_stream_fuzz_ready(const hookserve_stream_fuzz_conn_t *conn,
                                        const fixture_client_t *client) {
    if (client->closed || conn->sent >= conn->length) return false;
    return client->more_len == 0;
}

static bool hookserve_stream_fuzz_feed_one(hookserve_stream_fuzz_run_t *run) {
    for (uint32_t tries = 0; tries < run->count; tries++) {
        uint32_t index = (run->cursor + tries) % run->count;
        hookserve_stream_fuzz_conn_t *conn = &run->conn[index];
        fixture_client_t *client = run->client[index];
        size_t left;
        size_t take;
        if (!hookserve_stream_fuzz_ready(conn, client)) continue;
        left = conn->length - conn->sent;
        take = left < conn->chunk ? left : conn->chunk;
        hookserve_stream_fuzz_require(hookserve_test_net_feed(client, conn->bytes + conn->sent, take));
        conn->sent += take;
        run->cursor = (index + 1u) % run->count;
        return true;
    }
    return false;
}

static void hookserve_stream_fuzz_simulate(hookserve_stream_fuzz_run_t *run, hookserve_counters_t *previous) {
    hookserve_stream_fuzz_turn(previous);
    for (uint32_t step = 0; step < HOOKSERVE_STREAM_FUZZ_MAX_STEPS; step++) {
        if (!hookserve_stream_fuzz_feed_one(run)) break;
        hookserve_test_wait(HOOKSERVE_STREAM_FUZZ_STEP_MS);
        hookserve_stream_fuzz_turn(previous);
    }
}

static bool hookserve_stream_fuzz_all_closed(const hookserve_stream_fuzz_run_t *run) {
    for (uint32_t index = 0; index < run->count; index++) {
        if (!run->client[index]->closed) return false;
    }
    return true;
}

static void hookserve_stream_fuzz_close_all(hookserve_stream_fuzz_run_t *run, hookserve_counters_t *previous) {
    for (uint32_t round = 0; round < HOOKSERVE_STREAM_FUZZ_CLOSE_ROUNDS; round++) {
        if (hookserve_stream_fuzz_all_closed(run)) return;
        hookserve_test_wait(HOOKSERVE_STREAM_FUZZ_CLOSE_WAIT_MS);
        hookserve_stream_fuzz_turn(previous);
    }
    hookserve_stream_fuzz_require(hookserve_stream_fuzz_all_closed(run));
}

static void hookserve_stream_fuzz_check_answers(const hookserve_stream_fuzz_run_t *run) {
    hookserve_stream_fuzz_require(!hookserve_test_net_overlong());
    for (uint32_t index = 0; index < run->count; index++) {
        const fixture_client_t *client = run->client[index];
        hookserve_stream_fuzz_require(client != NULL);
        hookserve_stream_fuzz_require(client->closed);
        hookserve_stream_fuzz_require(client->out_len <= FIXTURE_OUT_BYTES);
    }
}

static uint8_t hookserve_stream_fuzz_product(hooks_product_t product) {
    if (product == HOOKS_PRODUCT_PAGE) return HOOKS_RECEIVED_PRODUCT_PAGE;
    return HOOKS_RECEIVED_PRODUCT_INSTAGRAM;
}

static hooks_bytes_t hookserve_stream_fuzz_secret(hooks_product_t product) {
    if (product == HOOKS_PRODUCT_PAGE) return (hooks_bytes_t){fixture_page_secret, fixture_page_secret_bytes};
    return (hooks_bytes_t){fixture_instagram_secret, fixture_instagram_secret_bytes};
}

static bool hookserve_stream_fuzz_delivery(hooks_route_t route) {
    return route == HOOKS_ROUTE_DELIVERY_PAGE || route == HOOKS_ROUTE_DELIVERY_INSTAGRAM;
}

static bool hookserve_stream_fuzz_body_span(const hookserve_stream_fuzz_conn_t *conn,
                                            const hooks_request_t *request, hooks_bytes_t *body) {
    if (request->head_bytes > conn->sent) return false;
    if (request->body_bytes < 1) return false;
    if (request->body_bytes > HOOKS_BODY_BYTES_MAX) return false;
    if (conn->sent - request->head_bytes < request->body_bytes) return false;
    *body = (hooks_bytes_t){conn->bytes + request->head_bytes, request->body_bytes};
    return true;
}

static void hookserve_stream_fuzz_accept(const hookserve_stream_fuzz_run_t *run, uint32_t index,
                                         hookserve_stream_fuzz_accept_t *accept) {
    const hookserve_stream_fuzz_conn_t *conn = &run->conn[index];
    hooks_request_t request;
    hooks_bytes_t body;
    hooks_body_decision_t decision;
    accept->valid = false;
    if (conn->sent == 0) return;
    if (hooks_head_check(&fixture_driver.config.hooks, conn->bytes, conn->sent, &request) != HOOKS_HEAD_ADMITTED) return;
    if (!hookserve_stream_fuzz_delivery(request.route)) return;
    if (!hookserve_stream_fuzz_body_span(conn, &request, &body)) return;
    decision = hooks_body_decide(&request, body, hookserve_stream_fuzz_secret(request.product));
    if (decision.result != HOOKS_BODY_STORE) return;
    if (decision.product != request.product) return;
    accept->valid = true;
    accept->body = body.bytes;
    accept->length = body.length;
    accept->product = hookserve_stream_fuzz_product(decision.product);
    hookserve_stream_fuzz_require(hookserve_test_hash(body.bytes, body.length, accept->hash));
}

static void hookserve_stream_fuzz_accepts(const hookserve_stream_fuzz_run_t *run,
                                          hookserve_stream_fuzz_accepts_t *accepts) {
    for (uint32_t index = 0; index < run->count; index++) {
        hookserve_stream_fuzz_accept(run, index, &accepts->row[index]);
    }
}

static bool hookserve_stream_fuzz_hook_matches(const hooks_received *hook,
                                               const hookserve_stream_fuzz_accept_t *accept) {
    if (!accept->valid) return false;
    if (accept->product != hook->product) return false;
    if (accept->length != hook->byte_count) return false;
    return memcmp(accept->hash, hook->blob_hash, IO_HASH_BYTES) == 0;
}

static bool hookserve_stream_fuzz_stream_unique(uint32_t stored_index) {
    const io_blob_stored *stored = &fixture_book.history_storings[stored_index];
    for (uint32_t earlier = 0; earlier < stored_index; earlier++) {
        if (fixture_book.history_storings[earlier].stream == stored->stream) return false;
    }
    return true;
}

static bool hookserve_stream_fuzz_pair_ok(const hookserve_stream_fuzz_run_t *run,
                                          const hookserve_stream_fuzz_accepts_t *accepts,
                                          uint32_t stored_index, uint32_t hook_index) {
    const io_blob_stored *stored = &fixture_book.history_storings[stored_index];
    const hooks_received *hook = &fixture_book.history_hooks[hook_index];
    if (stored->bytes != hook->byte_count) return false;
    if (memcmp(stored->hash, hook->blob_hash, IO_HASH_BYTES) != 0) return false;
    if (!hookserve_stream_fuzz_stream_unique(stored_index)) return false;
    for (uint32_t index = 0; index < run->count; index++) {
        if (!hookserve_stream_fuzz_hook_matches(hook, &accepts->row[index])) continue;
        if (!hookserve_test_blob_is(hook->blob_hash, accepts->row[index].body, hook->byte_count)) return false;
        return true;
    }
    return false;
}

static void hookserve_stream_fuzz_walk(const hookserve_stream_fuzz_run_t *run,
                                       const hookserve_stream_fuzz_accepts_t *accepts) {
    bool saw_stored = false;
    uint32_t pending = 0;
    for (uint32_t position = 0; position < fixture_book.history_log_count; position++) {
        const fixture_history_event_t *event = &fixture_book.history_log[position];
        if (event->kind == FIXTURE_HISTORY_STORED) {
            hookserve_stream_fuzz_require(!saw_stored && event->index < FIXTURE_HISTORY_ROWS);
            pending = event->index;
            saw_stored = true;
        } else {
            hookserve_stream_fuzz_require(event->kind == FIXTURE_HISTORY_HOOK && saw_stored);
            hookserve_stream_fuzz_require(event->index < FIXTURE_HISTORY_ROWS);
            hookserve_stream_fuzz_require(hookserve_stream_fuzz_pair_ok(run, accepts, pending, event->index));
            saw_stored = false;
        }
    }
    hookserve_stream_fuzz_require(!saw_stored);
}

static void hookserve_stream_fuzz_counts_ok(void) {
    hookserve_stream_fuzz_require(fixture_book.history_hook_count == fixture_book.hooks);
    hookserve_stream_fuzz_require(fixture_book.history_stored_count == fixture_book.stored);
    hookserve_stream_fuzz_require(fixture_book.history_hook_count <= FIXTURE_HISTORY_ROWS);
    hookserve_stream_fuzz_require(fixture_book.history_stored_count <= FIXTURE_HISTORY_ROWS);
    hookserve_stream_fuzz_require(fixture_book.history_log_count ==
                                  fixture_book.history_hook_count + fixture_book.history_stored_count);
}

static void hookserve_stream_fuzz_check_records(const hookserve_stream_fuzz_run_t *run) {
    hookserve_stream_fuzz_counts_ok();
    hookserve_stream_fuzz_accepts(run, &hookserve_stream_fuzz_accepts_state);
    hookserve_stream_fuzz_walk(run, &hookserve_stream_fuzz_accepts_state);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hookserve_stream_fuzz_require(hookserve_test_start());
    memset(&hookserve_stream_fuzz_state, 0, sizeof hookserve_stream_fuzz_state);
    memset(&hookserve_stream_fuzz_accepts_state, 0, sizeof hookserve_stream_fuzz_accepts_state);
    hookserve_stream_fuzz_previous = fixture_driver.counters;
    hookserve_stream_fuzz_prepare(data, size, &hookserve_stream_fuzz_state);
    hookserve_stream_fuzz_simulate(&hookserve_stream_fuzz_state, &hookserve_stream_fuzz_previous);
    hookserve_stream_fuzz_close_all(&hookserve_stream_fuzz_state, &hookserve_stream_fuzz_previous);
    hookserve_stream_fuzz_check_answers(&hookserve_stream_fuzz_state);
    hookserve_stream_fuzz_check_records(&hookserve_stream_fuzz_state);
    return 0;
}
