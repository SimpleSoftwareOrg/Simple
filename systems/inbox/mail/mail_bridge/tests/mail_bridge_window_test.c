#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum { MBRIDGE_TEST_WINDOW_SINK_BYTES = 256 };

typedef struct mbridge_test_window_sink {
    unsigned char bytes[MBRIDGE_TEST_WINDOW_SINK_BYTES];
    uint32_t reserves;
    uint32_t commits;
    uint32_t length;
    uint16_t kind;
} mbridge_test_window_sink;

static mbridge_test_window_sink mbridge_test_window_out;
static mail_bridge_state mbridge_test_window_state;

static const uint8_t mbridge_test_window_ready_id[MAIL_ID_BYTES] = {
    0xD4, 0x06, 0xCF, 0x57, 0xC4, 0x3A, 0x19, 0x6E,
    0x96, 0xBC, 0x03, 0x34, 0x1F, 0xCF, 0x7C, 0x70
};

static void mbridge_test_window_pattern(void *target, size_t bytes, uint8_t seed) {
    unsigned char *region = target;
    for (size_t index = 0; index < bytes; index++) {
        region[index] = (uint8_t)((uint32_t)seed + (uint32_t)index * 7U);
    }
}

static bool mbridge_test_window_all_zero(const void *data, size_t bytes) {
    const unsigned char *region = data;
    for (size_t index = 0; index < bytes; index++) {
        if (region[index] != 0U) return false;
    }
    return true;
}

static unsigned char *mbridge_test_window_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    mbridge_test_window_sink *sink = out->host;
    sink->reserves += 1U;
    if (len > sizeof sink->bytes) return NULL;
    sink->kind = kind;
    sink->length = len;
    return sink->bytes;
}

static void mbridge_test_window_commit(ev_out *out) {
    mbridge_test_window_sink *sink = out->host;
    sink->commits += 1U;
}

static void *mbridge_test_window_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0U;
    return NULL;
}

static const ev_handler *mbridge_test_window_handler(uint16_t kind) {
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        if (mail_bridge_module.handlers[index].kind == kind) return &mail_bridge_module.handlers[index];
    }
    return NULL;
}

static const ev_fold *mbridge_test_window_fold_row(uint16_t kind) {
    const ev_selector *selector = &mail_bridge_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static const ev_out_ops mbridge_test_window_out_ops = {
    .reserve = mbridge_test_window_reserve,
    .commit = mbridge_test_window_commit,
    .scratch = mbridge_test_window_scratch,
};

static void mbridge_test_window_call(const ev_handler *handler, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = handler->kind, .time_us = 123456789};
    ev_view_read read = {.state = &mbridge_test_window_state, .bytes = sizeof mbridge_test_window_state};
    ev_view view = {.reads = &read, .read_count = 1U};
    ev_out out = {.ops = &mbridge_test_window_out_ops, .host = &mbridge_test_window_out};
    memset(&mbridge_test_window_out, 0, sizeof mbridge_test_window_out);
    handler->handle(&view, &head, payload, &out);
}

static void mbridge_test_window_invoke_mapping(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    const ev_handler *handler = mbridge_test_window_handler(kind);
    CHECK(test, handler != NULL);
    if (handler == NULL) return;
    mbridge_test_window_call(handler, payload, len);
    CHECK_EQ_U64(test, mbridge_test_window_out.reserves, 1);
    CHECK_EQ_U64(test, mbridge_test_window_out.commits, 1);
}

static void mbridge_test_window_invoke_refusal(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    const ev_handler *handler = mbridge_test_window_handler(kind);
    CHECK(test, handler != NULL);
    if (handler == NULL) return;
    mbridge_test_window_call(handler, payload, len);
    CHECK_EQ_U64(test, mbridge_test_window_out.reserves, 0);
    CHECK_EQ_U64(test, mbridge_test_window_out.commits, 0);
}

static bool mbridge_test_window_fold(uint16_t kind, const void *payload, uint32_t len) {
    const ev_fold *fold = mbridge_test_window_fold_row(kind);
    ev_head head = {.len = len, .kind = kind, .time_us = 123456789};
    if (fold == NULL || fold->fold == NULL) return false;
    fold->fold(&mbridge_test_window_state, &head, payload);
    return true;
}

static void mbridge_test_window_prepare(ctest_t *test, sources_message_window *window,
                                        mail_message_received *input) {
    static sources_message_ready ready;
    mbridge_test_window_pattern(&ready, sizeof ready, 0x21U);
    ready.channel = 5U;
    memset(&mbridge_test_window_state, 0, sizeof mbridge_test_window_state);
    CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_READY, &ready, sizeof ready));
    CHECK_EQ_U64(test, mbridge_test_window_state.next, 1);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].used, 1);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 0);
    CHECK_EQ_MEM(test, mbridge_test_window_state.pending[0].message_id, 16, mbridge_test_window_ready_id, 16);
    CHECK_EQ_MEM(test, mbridge_test_window_state.pending[0].window.ext_id_hash, 32, ready.ext_id_hash, 32);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].window.window_closes_utc, 0);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].window.channel, 5);
    CHECK(test, mbridge_test_window_all_zero(mbridge_test_window_state.pending[0].window.reserved, 7));
    mbridge_test_window_pattern(window, sizeof *window, 0x81U);
    window->window_closes_utc = 1769943600;
    window->channel = 5U;
    memcpy(window->ext_id_hash, ready.ext_id_hash, MAIL_HASH_BYTES);
    CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_WINDOW, window, sizeof *window));
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 1);
    CHECK_EQ_MEM(test, &mbridge_test_window_state.pending[0].window, 48, window, 48);
    mbridge_test_window_pattern(input, sizeof *input, 0x41U);
    memcpy(input->message_id, mbridge_test_window_ready_id, MAIL_ID_BYTES);
}

static void t_sources_message_window_to_mail_receive_window(ctest_t *test) {
    static sources_message_window window;
    static mail_message_received input;
    mbridge_test_window_prepare(test, &window, &input);
    mbridge_test_window_invoke_mapping(test, MAIL_MESSAGE_RECEIVED, &input, sizeof input);
    CHECK_EQ_U64(test, mbridge_test_window_out.kind, MAIL_RECEIVE_WINDOW);
    CHECK_EQ_U64(test, mbridge_test_window_out.length, 48);
    CHECK_EQ_MEM(test, mbridge_test_window_out.bytes, 48, &window, 48);
}

static void t_mail_bridge_received_clears_ready_entry(ctest_t *test) {
    static sources_message_window window;
    static mail_message_received input;
    mbridge_test_window_prepare(test, &window, &input);
    mbridge_test_window_invoke_mapping(test, MAIL_MESSAGE_RECEIVED, &input, sizeof input);
    CHECK(test, mbridge_test_window_fold(MAIL_MESSAGE_RECEIVED, &input, sizeof input));
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].used, 0);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 0);
    mbridge_test_window_invoke_refusal(test, MAIL_MESSAGE_RECEIVED, &input, sizeof input);
}

static void t_mail_bridge_received_without_state_emits_nothing(ctest_t *test) {
    static mail_message_received input;
    mbridge_test_window_pattern(&input, sizeof input, 0x42U);
    mbridge_test_window_invoke_refusal(test, MAIL_MESSAGE_RECEIVED, &input, sizeof input);
}

static void t_mail_bridge_unmatched_message_received_emits_nothing(ctest_t *test) {
    static mail_message_received input;
    memset(&mbridge_test_window_state, 0, sizeof mbridge_test_window_state);
    mbridge_test_window_pattern(&input, sizeof input, 0x43U);
    mbridge_test_window_invoke_refusal(test, MAIL_MESSAGE_RECEIVED, &input, sizeof input);
}

static void t_mail_bridge_nonpositive_window_closes_dropped(ctest_t *test) {
    static const int64_t bad_closes[] = {0, -1, INT64_MIN};
    static sources_message_ready ready;
    static sources_message_window window;
    memset(&mbridge_test_window_state, 0, sizeof mbridge_test_window_state);
    mbridge_test_window_pattern(&ready, sizeof ready, 0x21U);
    ready.channel = 5U;
    CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_READY, &ready, sizeof ready));
    for (size_t index = 0; index < sizeof bad_closes / sizeof bad_closes[0]; index++) {
        mbridge_test_window_pattern(&window, sizeof window, 0x81U);
        memcpy(window.ext_id_hash, ready.ext_id_hash, MAIL_HASH_BYTES);
        window.channel = 5U;
        window.window_closes_utc = bad_closes[index];
        CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_WINDOW, &window, sizeof window));
        CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 0);
        CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].window.window_closes_utc, 0);
    }
}

static void t_mail_bridge_unmatched_window_channel_or_hash_dropped(ctest_t *test) {
    static sources_message_ready ready;
    static sources_message_window window;
    memset(&mbridge_test_window_state, 0, sizeof mbridge_test_window_state);
    mbridge_test_window_pattern(&ready, sizeof ready, 0x21U);
    ready.channel = 5U;
    CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_READY, &ready, sizeof ready));
    mbridge_test_window_pattern(&window, sizeof window, 0x81U);
    window.window_closes_utc = 1769943600;
    window.channel = 6U;
    memcpy(window.ext_id_hash, ready.ext_id_hash, MAIL_HASH_BYTES);
    CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_WINDOW, &window, sizeof window));
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 0);
    window.channel = 5U;
    window.ext_id_hash[0] ^= 0x01U;
    CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_WINDOW, &window, sizeof window));
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 0);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].window.window_closes_utc, 0);
}

static void t_mail_bridge_pending_ring_replaces_oldest_at_32(ctest_t *test) {
    static sources_message_ready oldest_remaining;
    static sources_message_ready last;
    static uint8_t expected_id[MAIL_ID_BYTES];
    memset(&mbridge_test_window_state, 0, sizeof mbridge_test_window_state);
    for (uint16_t number = 0; number < 33U; number++) {
        mbridge_test_window_pattern(&last, sizeof last, (uint8_t)(number + 1U));
        last.channel = (uint8_t)((number % 15U) + 1U);
        CHECK(test, mbridge_test_window_fold(SOURCES_MESSAGE_READY, &last, sizeof last));
        if (number == 1U) oldest_remaining = last;
    }
    CHECK_EQ_U64(test, mbridge_test_window_state.next, 1);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].used, 1);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].ready, 0);
    CHECK_EQ_MEM(test, mbridge_test_window_state.pending[0].window.ext_id_hash, 32, last.ext_id_hash, 32);
    CHECK_EQ_U64(test, mbridge_test_window_state.pending[0].window.channel, last.channel);
    CHECK_EQ_MEM(test, mbridge_test_window_state.pending[1].window.ext_id_hash, 32, oldest_remaining.ext_id_hash, 32);
    CHECK(test, mail_messages_derive_id(last.channel, last.ext_id_hash, last.thread_key_hash, expected_id));
    CHECK_EQ_MEM(test, mbridge_test_window_state.pending[0].message_id, 16, expected_id, 16);
}

static void t_mail_bridge_blob_stored_emits_nothing(ctest_t *test) {
    static io_blob_stored input;
    mbridge_test_window_pattern(&input, sizeof input, 0x51U);
    mbridge_test_window_invoke_refusal(test, MAIL_IO_BLOB_STORED, &input, sizeof input);
}

CTEST_SUITE("mail_bridge_window",
            {"sources_message_window_to_mail_receive_window", t_sources_message_window_to_mail_receive_window},
            {"mail_bridge_received_clears_ready_entry", t_mail_bridge_received_clears_ready_entry},
            {"mail_bridge_received_without_state_emits_nothing",
             t_mail_bridge_received_without_state_emits_nothing},
            {"mail_bridge_unmatched_message_received_emits_nothing",
             t_mail_bridge_unmatched_message_received_emits_nothing},
            {"mail_bridge_nonpositive_window_closes_dropped", t_mail_bridge_nonpositive_window_closes_dropped},
            {"mail_bridge_unmatched_window_channel_or_hash_dropped",
             t_mail_bridge_unmatched_window_channel_or_hash_dropped},
            {"mail_bridge_pending_ring_replaces_oldest_at_32",
             t_mail_bridge_pending_ring_replaces_oldest_at_32},
            {"mail_bridge_blob_stored_emits_nothing", t_mail_bridge_blob_stored_emits_nothing})
