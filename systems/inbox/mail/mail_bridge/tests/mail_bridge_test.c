#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum { MBRIDGE_TEST_SINK_BYTES = 256 };

typedef struct mbridge_test_sink {
    unsigned char bytes[MBRIDGE_TEST_SINK_BYTES];
    uint32_t reserves;
    uint32_t commits;
    uint32_t length;
    uint16_t kind;
} mbridge_test_sink;

typedef struct mail_bridge_pair {
    uint16_t kind;
    const ev_entry *entry;
    uint16_t emit_kind;
    const ev_entry *emit_entry;
} mail_bridge_pair;

static mbridge_test_sink mbridge_test_out;

static void mbridge_test_pattern(void *target, size_t bytes, uint8_t seed) {
    unsigned char *region = target;
    for (size_t index = 0; index < bytes; index++) {
        region[index] = (uint8_t)((uint32_t)seed + (uint32_t)index * 7U);
    }
}

static unsigned char *mbridge_test_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    mbridge_test_sink *sink = out->host;
    sink->reserves += 1U;
    if (len > sizeof sink->bytes) return NULL;
    sink->kind = kind;
    sink->length = len;
    return sink->bytes;
}

static void mbridge_test_commit(ev_out *out) {
    mbridge_test_sink *sink = out->host;
    sink->commits += 1U;
}

static void *mbridge_test_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0U;
    return NULL;
}

static const ev_handler *mbridge_test_handler(uint16_t kind) {
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        if (mail_bridge_module.handlers[index].kind == kind) return &mail_bridge_module.handlers[index];
    }
    return NULL;
}

static const ev_out_ops mbridge_test_out_ops = {.reserve = mbridge_test_reserve, .commit = mbridge_test_commit, .scratch = mbridge_test_scratch};

static void mbridge_test_call(const ev_handler *handler, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = handler->kind, .time_us = 123456789};
    ev_view view;
    ev_out out = {.ops = &mbridge_test_out_ops, .host = &mbridge_test_out};
    memset(&view, 0, sizeof view);
    memset(&mbridge_test_out, 0, sizeof mbridge_test_out);
    handler->handle(&view, &head, payload, &out);
}

static void mbridge_test_invoke_mapping(ctest_t *test, uint16_t kind, const void *payload, uint32_t len) {
    const ev_handler *handler = mbridge_test_handler(kind);
    CHECK(test, handler != NULL);
    if (handler == NULL) return;
    mbridge_test_call(handler, payload, len);
    CHECK_EQ_U64(test, mbridge_test_out.reserves, 1);
    CHECK_EQ_U64(test, mbridge_test_out.commits, 1);
}

static void mbridge_test_check_pair(ctest_t *test, const ev_handler *handler, const mail_bridge_pair *pair) {
    CHECK(test, handler->kind == pair->kind);
    CHECK(test, handler->entry == pair->entry);
    CHECK_EQ_U64(test, handler->emit_count, 1);
    CHECK(test, handler->emits != NULL);
    if (handler->emits != NULL) {
        CHECK(test, handler->emits[0].kind == pair->emit_kind);
        CHECK(test, handler->emits[0].entry == pair->emit_entry);
        CHECK_EQ_U64(test, handler->emits[0].most, 1);
    }
}

static void mail_bridge_pairs_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, mail_bridge_module.name, "mail.bridge");
    CHECK_EQ_U64(test, mail_bridge_module.handler_count, 10);
    CHECK_EQ_U64(test, mail_bridge_module.state_bytes, sizeof(mail_bridge_state));
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[0],
                            &(const mail_bridge_pair){SOURCES_MESSAGE_READY, &sources_message_ready_entry,
                                                      MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry});
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[1],
                            &(const mail_bridge_pair){SOURCES_RECIPIENT_BLOB, &sources_recipient_blob_entry,
                                                      MAIL_RECIPIENT_BLOB, &mail_recipient_blob_entry});
}

static void mail_bridge_send_pairs_pinned(ctest_t *test) {
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[2],
                            &(const mail_bridge_pair){MAIL_SEND_WANTED, &mail_send_wanted_entry,
                                                      SOURCES_SEND_WANTED, &sources_send_wanted_entry});
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[3],
                            &(const mail_bridge_pair){MAIL_SEND_CANCEL, &mail_send_cancel_entry,
                                                      SOURCES_SEND_CANCEL, &sources_send_cancel_entry});
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[4],
                            &(const mail_bridge_pair){SOURCES_SEND_ENDED, &sources_send_ended_entry,
                                                      MAIL_SEND_ENDED, &mail_send_ended_entry});
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[5],
                            &(const mail_bridge_pair){MAIL_MESSAGE_RECEIVED, &mail_message_received_entry,
                                                      MAIL_RECEIVE_WINDOW, &mail_receive_window_entry});
    CHECK(test, mail_bridge_module.handlers[6].kind == MAIL_IO_BLOB_STORED);
    CHECK(test, mail_bridge_module.handlers[6].entry == &io_blob_stored_entry);
    CHECK_EQ_U64(test, mail_bridge_module.handlers[6].emit_count, 0);
    CHECK(test, mail_bridge_module.handlers[6].handle != NULL);
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[7],
                            &(const mail_bridge_pair){SOURCES_RECIPIENT_BLOB_LONG, &sources_recipient_blob_long_entry,
                                                      MAIL_RECIPIENT_BLOB_LONG, &mail_recipient_blob_long_entry});
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[8],
                            &(const mail_bridge_pair){MAIL_SEND_WANTED_LONG, &mail_send_wanted_long_entry,
                                                      SOURCES_SEND_WANTED_LONG, &sources_send_wanted_long_entry});
    mbridge_test_check_pair(test, &mail_bridge_module.handlers[9],
                            &(const mail_bridge_pair){MAIL_SEND_WANTED_PAGE, &mail_send_wanted_page_entry,
                                                      SOURCES_SEND_WANTED_PAGE, &sources_send_wanted_page_entry});
}

static void mail_bridge_selector_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, mail_bridge_module.selector_count, 1);
    CHECK_EQ_STR(test, mail_bridge_module.selectors[0].name, "mail.bridge_windows");
    CHECK_EQ_U64(test, mail_bridge_module.selectors[0].bytes, sizeof(mail_bridge_state));
    CHECK_EQ_U64(test, mail_bridge_module.selectors[0].fold_count, 3);
    CHECK_EQ_U64(test, mail_bridge_module.read_count, 1);
    CHECK_EQ_STR(test, mail_bridge_module.reads[0].selector, "mail.bridge_windows");
}

static void t_sources_message_ready_to_mail_receive_message(ctest_t *test) {
    static sources_message_ready input;
    mbridge_test_pattern(&input, sizeof input, 0x11U);
    mbridge_test_invoke_mapping(test, SOURCES_MESSAGE_READY, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 136);
    CHECK_EQ_U64(test, mbridge_test_out.kind, MAIL_RECEIVE_MESSAGE);
    CHECK_EQ_U64(test, mbridge_test_out.length, 136);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 136, &input, 136);
}

static void t_sources_recipient_blob_to_mail_recipient_blob(ctest_t *test) {
    static sources_recipient_blob input;
    mbridge_test_pattern(&input, sizeof input, 0x12U);
    mbridge_test_invoke_mapping(test, SOURCES_RECIPIENT_BLOB, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 104);
    CHECK_EQ_U64(test, mbridge_test_out.kind, MAIL_RECIPIENT_BLOB);
    CHECK_EQ_U64(test, mbridge_test_out.length, 104);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 104, &input, 104);
}

static void t_sources_recipient_blob_long_to_mail_recipient_blob_long(ctest_t *test) {
    static sources_recipient_blob input;
    mbridge_test_pattern(&input, sizeof input, 0x13U);
    mbridge_test_invoke_mapping(test, SOURCES_RECIPIENT_BLOB_LONG, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 104);
    CHECK_EQ_U64(test, mbridge_test_out.kind, MAIL_RECIPIENT_BLOB_LONG);
    CHECK_EQ_U64(test, mbridge_test_out.length, 104);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 104, &input, 104);
}

static void t_mail_send_wanted_to_sources_send_wanted(ctest_t *test) {
    static mail_send_wanted input;
    mbridge_test_pattern(&input, sizeof input, 0x14U);
    mbridge_test_invoke_mapping(test, MAIL_SEND_WANTED, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 160);
    CHECK_EQ_U64(test, mbridge_test_out.kind, SOURCES_SEND_WANTED);
    CHECK_EQ_U64(test, mbridge_test_out.length, 160);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 160, &input, 160);
}

static void t_mail_send_wanted_long_to_sources_send_wanted_long(ctest_t *test) {
    static mail_send_wanted input;
    mbridge_test_pattern(&input, sizeof input, 0x15U);
    mbridge_test_invoke_mapping(test, MAIL_SEND_WANTED_LONG, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 160);
    CHECK_EQ_U64(test, mbridge_test_out.kind, SOURCES_SEND_WANTED_LONG);
    CHECK_EQ_U64(test, mbridge_test_out.length, 160);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 160, &input, 160);
}

static void t_mail_send_wanted_page_to_sources_send_wanted_page(ctest_t *test) {
    static mail_send_wanted_page input;
    mbridge_test_pattern(&input, sizeof input, 0x16U);
    mbridge_test_invoke_mapping(test, MAIL_SEND_WANTED_PAGE, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 168);
    CHECK_EQ_U64(test, mbridge_test_out.kind, SOURCES_SEND_WANTED_PAGE);
    CHECK_EQ_U64(test, mbridge_test_out.length, 168);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 168, &input, 168);
}

static void t_mail_send_cancel_to_sources_send_cancel(ctest_t *test) {
    static mail_send_cancel input;
    mbridge_test_pattern(&input, sizeof input, 0x17U);
    mbridge_test_invoke_mapping(test, MAIL_SEND_CANCEL, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 24);
    CHECK_EQ_U64(test, mbridge_test_out.kind, SOURCES_SEND_CANCEL);
    CHECK_EQ_U64(test, mbridge_test_out.length, 24);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 24, &input, 24);
}

static void t_sources_send_ended_to_mail_send_ended(ctest_t *test) {
    static sources_send_ended input;
    mbridge_test_pattern(&input, sizeof input, 0x18U);
    mbridge_test_invoke_mapping(test, SOURCES_SEND_ENDED, &input, sizeof input);
    CHECK_EQ_U64(test, sizeof input, 64);
    CHECK_EQ_U64(test, mbridge_test_out.kind, MAIL_SEND_ENDED);
    CHECK_EQ_U64(test, mbridge_test_out.length, 64);
    CHECK_EQ_MEM(test, mbridge_test_out.bytes, 64, &input, 64);
}

static void mbridge_test_check_fixed_entry(ctest_t *test, const ev_entry *entry) {
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_U64(test, entry->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, entry->tail_max_bytes, 0);
}

static void t_mail_bridge_handlers_require_full_fixed_length(ctest_t *test) {
    CHECK_EQ_U64(test, mail_bridge_module.handler_count, 10);
    for (uint16_t index = 0; index < mail_bridge_module.handler_count; index++) {
        const ev_handler *handler = &mail_bridge_module.handlers[index];
        CHECK(test, handler->entry != NULL);
        if (handler->entry == NULL) continue;
        CHECK_EQ_U64(test, handler->least, handler->entry->fixed_bytes);
        mbridge_test_check_fixed_entry(test, handler->entry);
        for (uint16_t emit = 0; emit < handler->emit_count; emit++) {
            mbridge_test_check_fixed_entry(test, handler->emits[emit].entry);
        }
    }
    CHECK_EQ_U64(test, sizeof(sources_message_ready), 136);
    CHECK_EQ_U64(test, sizeof(mail_recipient_blob), 104);
    CHECK_EQ_U64(test, sizeof(mail_send_wanted), 160);
    CHECK_EQ_U64(test, sizeof(mail_send_wanted_page), 168);
    CHECK_EQ_U64(test, sizeof(mail_send_cancel), 24);
    CHECK_EQ_U64(test, sizeof(mail_send_ended), 64);
    CHECK_EQ_U64(test, sizeof(mail_receive_window), 48);
}

CTEST_SUITE("mail_bridge",
            {"mail_bridge_pairs_pinned", mail_bridge_pairs_pinned},
            {"mail_bridge_send_pairs_pinned", mail_bridge_send_pairs_pinned},
            {"mail_bridge_selector_pinned", mail_bridge_selector_pinned},
            {"sources_message_ready_to_mail_receive_message", t_sources_message_ready_to_mail_receive_message},
            {"sources_recipient_blob_to_mail_recipient_blob", t_sources_recipient_blob_to_mail_recipient_blob},
            {"sources_recipient_blob_long_to_mail_recipient_blob_long",
             t_sources_recipient_blob_long_to_mail_recipient_blob_long},
            {"mail_send_wanted_to_sources_send_wanted", t_mail_send_wanted_to_sources_send_wanted},
            {"mail_send_wanted_long_to_sources_send_wanted_long",
             t_mail_send_wanted_long_to_sources_send_wanted_long},
            {"mail_send_wanted_page_to_sources_send_wanted_page",
             t_mail_send_wanted_page_to_sources_send_wanted_page},
            {"mail_send_cancel_to_sources_send_cancel", t_mail_send_cancel_to_sources_send_cancel},
            {"sources_send_ended_to_mail_send_ended", t_sources_send_ended_to_mail_send_ended},
            {"mail_bridge_handlers_require_full_fixed_length",
             t_mail_bridge_handlers_require_full_fixed_length})
