#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

typedef struct mail_bridge_pair {
    uint16_t kind;
    const ev_entry *entry;
    uint16_t emit_kind;
    const ev_entry *emit_entry;
} mail_bridge_pair;

static void check_pair(ctest_t *test, const ev_handler *handler, const mail_bridge_pair *pair) {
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
    check_pair(test, &mail_bridge_module.handlers[0],
               &(const mail_bridge_pair){SOURCES_MESSAGE_READY, &sources_message_ready_entry,
                                         MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry});
    check_pair(test, &mail_bridge_module.handlers[1],
               &(const mail_bridge_pair){SOURCES_RECIPIENT_BLOB, &sources_recipient_blob_entry,
                                         MAIL_RECIPIENT_BLOB, &mail_recipient_blob_entry});
}

static void mail_bridge_send_pairs_pinned(ctest_t *test) {
    check_pair(test, &mail_bridge_module.handlers[2],
               &(const mail_bridge_pair){MAIL_SEND_WANTED, &mail_send_wanted_entry,
                                         SOURCES_SEND_WANTED, &sources_send_wanted_entry});
    check_pair(test, &mail_bridge_module.handlers[3],
               &(const mail_bridge_pair){MAIL_SEND_CANCEL, &mail_send_cancel_entry,
                                         SOURCES_SEND_CANCEL, &sources_send_cancel_entry});
    check_pair(test, &mail_bridge_module.handlers[4],
               &(const mail_bridge_pair){SOURCES_SEND_ENDED, &sources_send_ended_entry,
                                         MAIL_SEND_ENDED, &mail_send_ended_entry});
    check_pair(test, &mail_bridge_module.handlers[5],
               &(const mail_bridge_pair){MAIL_MESSAGE_RECEIVED, &mail_message_received_entry,
                                         MAIL_RECEIVE_WINDOW, &mail_receive_window_entry});
    CHECK(test, mail_bridge_module.handlers[6].kind == MAIL_IO_BLOB_STORED);
    CHECK(test, mail_bridge_module.handlers[6].entry == &io_blob_stored_entry);
    CHECK_EQ_U64(test, mail_bridge_module.handlers[6].emit_count, 0);
    CHECK(test, mail_bridge_module.handlers[6].handle != NULL);
    check_pair(test, &mail_bridge_module.handlers[7],
               &(const mail_bridge_pair){SOURCES_RECIPIENT_BLOB_LONG, &sources_recipient_blob_long_entry,
                                         MAIL_RECIPIENT_BLOB_LONG, &mail_recipient_blob_long_entry});
    check_pair(test, &mail_bridge_module.handlers[8],
               &(const mail_bridge_pair){MAIL_SEND_WANTED_LONG, &mail_send_wanted_long_entry,
                                         SOURCES_SEND_WANTED_LONG, &sources_send_wanted_long_entry});
    check_pair(test, &mail_bridge_module.handlers[9],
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

CTEST_SUITE("mail_bridge",
            {"mail_bridge_pairs_pinned", mail_bridge_pairs_pinned},
            {"mail_bridge_send_pairs_pinned", mail_bridge_send_pairs_pinned},
            {"mail_bridge_selector_pinned", mail_bridge_selector_pinned})
