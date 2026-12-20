#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

static void t_catalog_identity_and_counts_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, mail_catalog.name, "inbox.mail");
    CHECK_EQ_U64(test, mail_catalog.scope, 1);
    CHECK_EQ_U64(test, MAIL_SYSTEM_NUMBER, 8);
    CHECK_EQ_U64(test, mail_catalog.entry_count, 14);
    CHECK_EQ_U64(test, mail_catalog.library_count, 1);
    CHECK(test, mail_catalog.libraries[0] == &clock_library);
}

static void t_entry_kinds_and_names_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_RECEIVE_MESSAGE, 4096);
    CHECK_EQ_U64(test, MAIL_MARK_SEEN, 4097);
    CHECK_EQ_U64(test, MAIL_MARK_ANSWERED, 4098);
    CHECK_EQ_U64(test, MAIL_MARK_DROPPED, 4099);
    CHECK_EQ_U64(test, MAIL_SET_RETENTION, 4100);
    CHECK_EQ_U64(test, MAIL_THREAD_OPENED, 4101);
    CHECK_EQ_U64(test, MAIL_MESSAGE_RECEIVED, 4102);
    CHECK_EQ_U64(test, MAIL_MESSAGE_SEEN, 4103);
    CHECK_EQ_U64(test, MAIL_MESSAGE_ANSWERED, 4104);
    CHECK_EQ_U64(test, MAIL_MESSAGE_DROPPED, 4105);
    CHECK_EQ_U64(test, MAIL_MESSAGE_REMOVED, 4106);
    CHECK_EQ_U64(test, MAIL_RETENTION_SET, 4107);
    CHECK_EQ_U64(test, MAIL_REJECTED, 4108);
    CHECK_EQ_U64(test, MAIL_CLOCK_TICK, 4109);
    CHECK_EQ_STR(test, mail_catalog.entries[0]->name, "mail.receive_message");
    CHECK_EQ_STR(test, mail_catalog.entries[10]->name, "mail.message_removed");
    CHECK_EQ_STR(test, mail_catalog.entries[12]->name, "mail.rejected");
    CHECK_EQ_STR(test, mail_catalog.entries[13]->name, "clock.tick");
}

static void t_struct_sizes_and_offsets_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mail_receive_message), 136);
    CHECK_EQ_U64(test, offsetof(mail_receive_message, text_bytes), 128);
    CHECK_EQ_U64(test, offsetof(mail_receive_message, channel), 132);
    CHECK_EQ_U64(test, sizeof(mail_mark_state), 24);
    CHECK_EQ_U64(test, offsetof(mail_mark_state, person), 16);
    CHECK_EQ_U64(test, sizeof(mail_retention_set), 8);
    CHECK_EQ_U64(test, offsetof(mail_retention_set, channel), 4);
    CHECK_EQ_U64(test, sizeof(mail_thread_opened), 32);
    CHECK_EQ_U64(test, offsetof(mail_thread_opened, opened_utc), 16);
    CHECK_EQ_U64(test, sizeof(mail_message_received), 112);
    CHECK_EQ_U64(test, offsetof(mail_message_received, received_utc), 96);
    CHECK_EQ_U64(test, offsetof(mail_message_received, text_bytes), 104);
    CHECK_EQ_U64(test, offsetof(mail_message_received, channel), 108);
    CHECK_EQ_U64(test, sizeof(mail_state_changed), 32);
    CHECK_EQ_U64(test, offsetof(mail_state_changed, person), 24);
    CHECK_EQ_U64(test, sizeof(mail_message_removed), 64);
    CHECK_EQ_U64(test, offsetof(mail_message_removed, blob_hash), 16);
    CHECK_EQ_U64(test, offsetof(mail_message_removed, removed_utc), 48);
    CHECK_EQ_U64(test, offsetof(mail_message_removed, reason), 57);
    CHECK_EQ_U64(test, sizeof(mail_rejected), 24);
}

static void t_enums_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_ID_BYTES, 16);
    CHECK_EQ_U64(test, MAIL_HASH_BYTES, 32);
    CHECK_EQ_U64(test, MAIL_CHANNELS_MAX, 16);
    CHECK_EQ_U64(test, MAIL_TEXT_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, MAIL_RETENTION_MIN_DAYS, 1);
    CHECK_EQ_U64(test, MAIL_RETENTION_MAX_DAYS, 365);
    CHECK_EQ_U64(test, MAIL_RETENTION_OPEN_DEFAULT_DAYS, 30);
    CHECK_EQ_U64(test, MAIL_RETENTION_CLOSED_DEFAULT_DAYS, 7);
    CHECK_EQ_U64(test, MAIL_SECONDS_PER_DAY, 86400);
    CHECK_EQ_U64(test, MAIL_STATE_EMPTY, 0);
    CHECK_EQ_U64(test, MAIL_STATE_NEW, 1);
    CHECK_EQ_U64(test, MAIL_STATE_SEEN, 2);
    CHECK_EQ_U64(test, MAIL_STATE_ANSWERED, 3);
    CHECK_EQ_U64(test, MAIL_STATE_DROPPED, 4);
    CHECK_EQ_U64(test, MAIL_STATE_REMOVED, 5);
    CHECK_EQ_U64(test, MAIL_REMOVE_OPEN_RETENTION, 1);
    CHECK_EQ_U64(test, MAIL_REMOVE_CLOSED_RETENTION, 2);
    CHECK_EQ_U64(test, MAIL_REJECT_FULL, 1);
    CHECK_EQ_U64(test, MAIL_REJECT_BAD_CHANNEL, 2);
    CHECK_EQ_U64(test, MAIL_REJECT_BAD_HASH, 3);
    CHECK_EQ_U64(test, MAIL_REJECT_BAD_RETENTION, 4);
    CHECK_EQ_U64(test, MAIL_REJECT_BAD_TRANSITION, 5);
    CHECK_EQ_U64(test, MAIL_REJECT_NOT_FOUND, 6);
    CHECK_EQ_U64(test, MAIL_REJECT_BAD_INPUT, 7);
}

static void t_no_entry_carries_a_tail(ctest_t *test) {
    for (uint16_t index = 0; index < mail_catalog.entry_count; index++) {
        CHECK_EQ_I64(test, mail_catalog.entries[index]->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, mail_catalog.entries[index]->tail_max_bytes, 0);
    }
}

CTEST_SUITE("mail_catalog",
            {"catalog_identity_and_counts_pinned", t_catalog_identity_and_counts_pinned},
            {"entry_kinds_and_names_pinned", t_entry_kinds_and_names_pinned},
            {"struct_sizes_and_offsets_pinned", t_struct_sizes_and_offsets_pinned},
            {"enums_and_limits_pinned", t_enums_and_limits_pinned},
            {"no_entry_carries_a_tail", t_no_entry_carries_a_tail})
