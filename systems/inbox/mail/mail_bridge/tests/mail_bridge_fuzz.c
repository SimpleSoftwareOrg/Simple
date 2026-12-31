#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    MBRIDGE_FUZZ_SINK_BYTES = 256,
    MBRIDGE_FUZZ_EVENT_BYTES = 168,
    MBRIDGE_FUZZ_MAPS = 8
};

typedef struct mbridge_fuzz_sink {
    unsigned char bytes[MBRIDGE_FUZZ_SINK_BYTES];
    uint32_t reserves;
    uint32_t commits;
    uint32_t length;
    uint16_t kind;
} mbridge_fuzz_sink;

typedef struct mbridge_fuzz_map {
    uint16_t source_kind;
    uint16_t target_kind;
    uint32_t length;
} mbridge_fuzz_map;

static const mbridge_fuzz_map mbridge_test_fuzz_maps[MBRIDGE_FUZZ_MAPS] = {
    {SOURCES_MESSAGE_READY, MAIL_RECEIVE_MESSAGE, 136},
    {SOURCES_RECIPIENT_BLOB, MAIL_RECIPIENT_BLOB, 104},
    {MAIL_SEND_WANTED, SOURCES_SEND_WANTED, 160},
    {MAIL_SEND_CANCEL, SOURCES_SEND_CANCEL, 24},
    {SOURCES_SEND_ENDED, MAIL_SEND_ENDED, 64},
    {SOURCES_RECIPIENT_BLOB_LONG, MAIL_RECIPIENT_BLOB_LONG, 104},
    {MAIL_SEND_WANTED_LONG, SOURCES_SEND_WANTED_LONG, 160},
    {MAIL_SEND_WANTED_PAGE, SOURCES_SEND_WANTED_PAGE, 168},
};

static mbridge_fuzz_sink mbridge_test_fuzz_out;
static mail_bridge_state mbridge_test_fuzz_state;
static mail_bridge_state *mbridge_test_fuzz_view_state;

static void mbridge_test_fuzz_require(bool holds) {
    if (!holds) abort();
}

static unsigned char *mbridge_test_fuzz_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    mbridge_fuzz_sink *sink = out->host;
    sink->reserves += 1U;
    if (len > sizeof sink->bytes) return NULL;
    sink->kind = kind;
    sink->length = len;
    return sink->bytes;
}

static void mbridge_test_fuzz_commit(ev_out *out) {
    mbridge_fuzz_sink *sink = out->host;
    sink->commits += 1U;
}

static void *mbridge_test_fuzz_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0U;
    return NULL;
}

static const ev_handler *mbridge_test_fuzz_handler(uint16_t kind) {
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        if (mail_bridge_module.handlers[index].kind == kind) return &mail_bridge_module.handlers[index];
    }
    return NULL;
}

static const ev_fold *mbridge_test_fuzz_fold_row(uint16_t kind) {
    const ev_selector *selector = &mail_bridge_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static void mbridge_test_fuzz_payload(unsigned char *buffer, const uint8_t *data, size_t size) {
    size_t take = size < MBRIDGE_FUZZ_EVENT_BYTES ? size : MBRIDGE_FUZZ_EVENT_BYTES;
    memset(buffer, 0, MBRIDGE_FUZZ_EVENT_BYTES);
    if (take > 0U) memcpy(buffer, data, take);
}

static const ev_out_ops mbridge_test_fuzz_out_ops = {
    .reserve = mbridge_test_fuzz_reserve,
    .commit = mbridge_test_fuzz_commit,
    .scratch = mbridge_test_fuzz_scratch,
};

static void mbridge_test_fuzz_call(const ev_handler *handler, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = handler->kind, .seq = 1, .time_us = 123456789};
    ev_view view;
    ev_view_read read;
    ev_out out = {.ops = &mbridge_test_fuzz_out_ops, .host = &mbridge_test_fuzz_out};
    memset(&view, 0, sizeof view);
    memset(&read, 0, sizeof read);
    if (mbridge_test_fuzz_view_state != NULL) {
        read.state = mbridge_test_fuzz_view_state;
        read.bytes = sizeof *mbridge_test_fuzz_view_state;
        view.reads = &read;
        view.read_count = 1U;
    }
    memset(&mbridge_test_fuzz_out, 0, sizeof mbridge_test_fuzz_out);
    handler->handle(&view, &head, payload, &out);
}

static void mbridge_test_fuzz_fold_call(const ev_fold *fold, uint16_t kind, const void *payload) {
    ev_head head = {.len = 0, .kind = kind, .seq = 1, .time_us = 123456789};
    fold->fold(&mbridge_test_fuzz_state, &head, payload);
}

static void mbridge_test_fuzz_mapping(const mbridge_fuzz_map *map, const unsigned char *payload) {
    const ev_handler *handler = mbridge_test_fuzz_handler(map->source_kind);
    mbridge_test_fuzz_require(handler != NULL);
    mbridge_test_fuzz_view_state = NULL;
    mbridge_test_fuzz_call(handler, payload, map->length);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.reserves == 1U);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.commits == 1U);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.kind == map->target_kind);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.length == map->length);
    mbridge_test_fuzz_require(memcmp(mbridge_test_fuzz_out.bytes, payload, map->length) == 0);
}

static void mbridge_test_fuzz_state_path(const unsigned char *payload) {
    static sources_message_ready ready;
    static sources_message_window window;
    static unsigned char window_bytes[sizeof(sources_message_window)];
    static mail_message_received received;
    const ev_fold *ready_fold = mbridge_test_fuzz_fold_row(SOURCES_MESSAGE_READY);
    const ev_fold *window_fold = mbridge_test_fuzz_fold_row(SOURCES_MESSAGE_WINDOW);
    const ev_handler *handler = mbridge_test_fuzz_handler(MAIL_MESSAGE_RECEIVED);
    mbridge_test_fuzz_require(ready_fold != NULL && window_fold != NULL && handler != NULL);
    memcpy(&ready, payload, sizeof ready);
    memset(&mbridge_test_fuzz_state, 0, sizeof mbridge_test_fuzz_state);
    mbridge_test_fuzz_fold_call(ready_fold, SOURCES_MESSAGE_READY, &ready);
    memcpy(&window, payload, sizeof window);
    memcpy(window.ext_id_hash, mbridge_test_fuzz_state.pending[0].window.ext_id_hash, MAIL_HASH_BYTES);
    window.channel = mbridge_test_fuzz_state.pending[0].window.channel;
    window.window_closes_utc = 1769943600;
    memcpy(window_bytes, &window, sizeof window);
    mbridge_test_fuzz_fold_call(window_fold, SOURCES_MESSAGE_WINDOW, window_bytes);
    mbridge_test_fuzz_require(mbridge_test_fuzz_state.pending[0].ready == 1U);
    memset(&received, 0, sizeof received);
    memcpy(received.message_id, mbridge_test_fuzz_state.pending[0].message_id, MAIL_ID_BYTES);
    memcpy(received.thread_id, payload, sizeof received.thread_id);
    mbridge_test_fuzz_view_state = &mbridge_test_fuzz_state;
    mbridge_test_fuzz_call(handler, &received, sizeof received);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.reserves == 1U);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.commits == 1U);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.kind == MAIL_RECEIVE_WINDOW);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.length == 48U);
    mbridge_test_fuzz_require(memcmp(mbridge_test_fuzz_out.bytes, window_bytes, sizeof window) == 0);
}

static void mbridge_test_fuzz_blob_stored(const unsigned char *payload) {
    const ev_handler *handler = mbridge_test_fuzz_handler(MAIL_IO_BLOB_STORED);
    mbridge_test_fuzz_require(handler != NULL);
    mbridge_test_fuzz_view_state = NULL;
    mbridge_test_fuzz_call(handler, payload, sizeof(io_blob_stored));
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.reserves == 0U);
    mbridge_test_fuzz_require(mbridge_test_fuzz_out.commits == 0U);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static unsigned char payload[MBRIDGE_FUZZ_EVENT_BYTES];
    uint32_t pick = size > 0U ? (uint32_t)(data[0] % 10U) : 0U;
    const uint8_t *body = size > 1U ? data + 1 : data;
    size_t body_size = size > 1U ? size - 1U : 0U;
    mbridge_test_fuzz_payload(payload, body, body_size);
    if (pick < MBRIDGE_FUZZ_MAPS) {
        mbridge_test_fuzz_mapping(&mbridge_test_fuzz_maps[pick], payload);
    } else if (pick == MBRIDGE_FUZZ_MAPS) {
        mbridge_test_fuzz_state_path(payload);
    } else {
        mbridge_test_fuzz_blob_stored(payload);
    }
    return 0;
}
