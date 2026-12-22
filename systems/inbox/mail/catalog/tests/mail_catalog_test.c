#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

static void t_catalog_identity_and_counts_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, mail_catalog.name, "inbox.mail");
    CHECK_EQ_U64(test, mail_catalog.scope, 1);
    CHECK_EQ_U64(test, MAIL_SYSTEM_NUMBER, 8);
    CHECK_EQ_U64(test, mail_catalog.entry_count, 62);
    CHECK_EQ_U64(test, mail_catalog.library_count, 4);
    CHECK(test, mail_catalog.libraries[0] == &clock_library);
    CHECK(test, mail_catalog.libraries[1] == &call_library);
    CHECK(test, mail_catalog.libraries[2] == &declare_library);
    CHECK(test, mail_catalog.libraries[3] == &io_library);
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

static void t_reply_entry_kinds_and_names_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_REPLY_DRAFT, 4110);
    CHECK_EQ_U64(test, MAIL_REPLY_EDIT, 4111);
    CHECK_EQ_U64(test, MAIL_REPLY_REWRITE, 4112);
    CHECK_EQ_U64(test, MAIL_REPLY_APPROVE, 4113);
    CHECK_EQ_U64(test, MAIL_REPLY_WITHDRAW, 4114);
    CHECK_EQ_U64(test, MAIL_REPLY_RESOLVE_UNKNOWN, 4115);
    CHECK_EQ_U64(test, MAIL_SET_ANSWER_WINDOW, 4116);
    CHECK_EQ_U64(test, MAIL_REPLY_DRAFTED, 4117);
    CHECK_EQ_U64(test, MAIL_REPLY_EDITED, 4118);
    CHECK_EQ_U64(test, MAIL_REPLY_REWRITTEN, 4119);
    CHECK_EQ_U64(test, MAIL_REPLY_APPROVED, 4120);
    CHECK_EQ_U64(test, MAIL_REPLY_READY, 4121);
    CHECK_EQ_U64(test, MAIL_REPLY_SENT, 4122);
    CHECK_EQ_U64(test, MAIL_REPLY_FAILED, 4123);
    CHECK_EQ_U64(test, MAIL_REPLY_UNKNOWN, 4124);
    CHECK_EQ_U64(test, MAIL_REPLY_RESOLVED, 4125);
    CHECK_EQ_U64(test, MAIL_REPLY_WITHDRAWN, 4126);
    CHECK_EQ_U64(test, MAIL_ANSWER_WINDOW_SET, 4127);
    CHECK_EQ_U64(test, MAIL_REPLY_REJECTED, 4128);
    CHECK_EQ_U64(test, MAIL_RECEIVE_WINDOW, 4129);
    CHECK_EQ_STR(test, mail_catalog.entries[14]->name, "mail.reply_draft");
    CHECK_EQ_STR(test, mail_catalog.entries[25]->name, "mail.reply_ready");
    CHECK_EQ_STR(test, mail_catalog.entries[32]->name, "mail.reply_rejected");
    CHECK_EQ_STR(test, mail_catalog.entries[33]->name, "mail.receive_window");
}

static void t_reply_struct_sizes_and_offsets_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mail_reply_draft), 80);
    CHECK_EQ_U64(test, offsetof(mail_reply_draft, text_bytes), 64);
    CHECK_EQ_U64(test, offsetof(mail_reply_draft, author_kind), 72);
    CHECK_EQ_U64(test, sizeof(mail_reply_edit), 64);
    CHECK_EQ_U64(test, sizeof(mail_reply_rewrite), 64);
    CHECK_EQ_U64(test, sizeof(mail_reply_approve), 64);
    CHECK_EQ_U64(test, sizeof(mail_reply_withdraw), 24);
    CHECK_EQ_U64(test, sizeof(mail_reply_resolve_unknown), 64);
    CHECK_EQ_U64(test, sizeof(mail_answer_window_set), 8);
    CHECK_EQ_U64(test, sizeof(mail_reply_drafted), 120);
    CHECK_EQ_U64(test, sizeof(mail_reply_revised), 72);
    CHECK_EQ_U64(test, sizeof(mail_reply_approved), 72);
    CHECK_EQ_U64(test, sizeof(mail_reply_ready), 120);
    CHECK_EQ_U64(test, offsetof(mail_reply_ready, disclosure), 117);
    CHECK_EQ_U64(test, sizeof(mail_reply_sent), 64);
    CHECK_EQ_U64(test, sizeof(mail_reply_failed), 32);
    CHECK_EQ_U64(test, sizeof(mail_reply_unknown), 32);
    CHECK_EQ_U64(test, sizeof(mail_reply_resolved), 64);
    CHECK_EQ_U64(test, sizeof(mail_reply_withdrawn), 32);
    CHECK_EQ_U64(test, sizeof(mail_reply_rejected), 32);
    CHECK_EQ_U64(test, offsetof(mail_reply_rejected, detail_utc), 16);
    CHECK_EQ_U64(test, offsetof(mail_reply_rejected, reason), 24);
    CHECK_EQ_U64(test, MAIL_ANSWER_WINDOW_MAX_S, 31536000);
    CHECK_EQ_U64(test, MAIL_AUTHOR_PERSON, 1);
    CHECK_EQ_U64(test, MAIL_AUTHOR_MODEL, 2);
}

static void t_receive_window_struct_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(mail_receive_window), 48);
    CHECK_EQ_U64(test, offsetof(mail_receive_window, window_closes_utc), 32);
    CHECK_EQ_U64(test, offsetof(mail_receive_window, channel), 40);
    CHECK_EQ_U64(test, MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED, 17);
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
    for (uint16_t index = 0; index < 34; index++) {
        CHECK_EQ_I64(test, mail_catalog.entries[index]->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, mail_catalog.entries[index]->tail_max_bytes, 0);
    }
    for (uint16_t index = 39; index < 43; index++) {
        CHECK_EQ_I64(test, mail_catalog.entries[index]->tail, EV_TAIL_NONE);
        CHECK_EQ_U64(test, mail_catalog.entries[index]->tail_max_bytes, 0);
    }
}

static void t_inbox_tool_kinds_and_structs_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_CALL_ASKED, 4130);
    CHECK_EQ_U64(test, MAIL_CALL_REPLY, 4131);
    CHECK_EQ_U64(test, MAIL_DECLARE_ROW, 4132);
    CHECK_EQ_U64(test, MAIL_IO_BLOB_PART, 4133);
    CHECK_EQ_U64(test, MAIL_IO_BLOB_CLOSE, 4134);
    CHECK_EQ_U64(test, MAIL_ACCESS_SET, 4135);
    CHECK_EQ_U64(test, MAIL_THREAD_ERASED, 4136);
    CHECK_EQ_U64(test, MAIL_INBOX_VIEWED, 4137);
    CHECK_EQ_U64(test, MAIL_INBOX_ANSWERED, 4138);
    CHECK_EQ_U64(test, MAIL_CLOCK_WAKE, 4139);
    CHECK_EQ_STR(test, mail_catalog.entries[39]->name, "mail.access_set");
    CHECK_EQ_STR(test, mail_catalog.entries[40]->name, "mail.thread_erased");
    CHECK_EQ_STR(test, mail_catalog.entries[41]->name, "mail.inbox_viewed");
    CHECK_EQ_STR(test, mail_catalog.entries[42]->name, "mail.inbox_answered");
    CHECK_EQ_STR(test, mail_catalog.entries[43]->name, "clock.wake");
    CHECK_EQ_U64(test, MAIL_SETUP_VIEWED, 4140);
    CHECK_EQ_STR(test, mail_catalog.entries[44]->name, "mail.setup_viewed");
    CHECK_EQ_U64(test, sizeof(mail_access_set), 32);
    CHECK_EQ_U64(test, sizeof(mail_thread_erased), 32);
    CHECK_EQ_U64(test, sizeof(mail_inbox_viewed), 40);
    CHECK_EQ_U64(test, sizeof(mail_setup_viewed), 40);
    CHECK_EQ_U64(test, sizeof(mail_inbox_answered), 96);
}

static void t_inbox_tool_table_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, declare_table_check(&mail_inbox_table), DECLARE_FINE);
    CHECK_EQ_U64(test, mail_inbox_table.tool_count, 19);
    CHECK_EQ_STR(test, mail_inbox_rows[0].name, "inbox_waiting");
    CHECK_EQ_STR(test, mail_inbox_rows[1].name, "inbox_get");
    CHECK_EQ_STR(test, mail_inbox_rows[2].name, "inbox_seen");
    CHECK_EQ_STR(test, mail_inbox_rows[3].name, "inbox_dismiss");
    CHECK_EQ_STR(test, mail_inbox_rows[4].name, "inbox_reply_draft");
    CHECK_EQ_STR(test, mail_inbox_rows[5].name, "inbox_reply_draft_model");
    CHECK_EQ_STR(test, mail_inbox_rows[6].name, "inbox_reply_rewrite");
    CHECK_EQ_STR(test, mail_inbox_rows[7].name, "inbox_reply_approve");
    CHECK_EQ_STR(test, mail_inbox_rows[8].name, "inbox_reply_withdraw");
    CHECK_EQ_STR(test, mail_inbox_rows[9].name, "inbox_reply_resolve");
    CHECK_EQ_STR(test, mail_inbox_rows[10].name, "inbox_audit");
    CHECK_EQ_STR(test, mail_inbox_rows[11].name, "inbox_settings");
    CHECK_EQ_STR(test, mail_inbox_rows[12].name, "inbox_access_grant");
    CHECK_EQ_STR(test, mail_inbox_rows[13].name, "inbox_access_revoke");
    CHECK_EQ_STR(test, mail_inbox_rows[14].name, "inbox_window_set");
    CHECK_EQ_STR(test, mail_inbox_rows[15].name, "inbox_retention_set");
    CHECK_EQ_STR(test, mail_inbox_rows[16].name, "inbox_erase_thread");
    CHECK_EQ_STR(test, mail_inbox_rows[17].name, "inbox_link_thread_person");
    CHECK_EQ_STR(test, mail_inbox_rows[18].name, "inbox_unlink_thread_person");
}

static void t_mail_actor_entries_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_RECIPIENT_BLOB, 4141);
    CHECK_EQ_U64(test, MAIL_SEND_WANTED, 4142);
    CHECK_EQ_U64(test, MAIL_SEND_ENDED, 4143);
    CHECK_EQ_U64(test, MAIL_SEND_CANCEL, 4144);
    CHECK_EQ_U64(test, MAIL_REPLY_UNSUPPORTED, 4145);
    CHECK_EQ_U64(test, MAIL_SEND_REFUSED, 4146);
    CHECK_EQ_STR(test, mail_catalog.entries[45]->name, "mail.recipient_blob");
    CHECK_EQ_STR(test, mail_catalog.entries[46]->name, "mail.send_wanted");
    CHECK_EQ_STR(test, mail_catalog.entries[47]->name, "mail.send_ended");
    CHECK_EQ_STR(test, mail_catalog.entries[48]->name, "mail.send_cancel");
    CHECK_EQ_STR(test, mail_catalog.entries[49]->name, "mail.reply_unsupported");
    CHECK_EQ_STR(test, mail_catalog.entries[50]->name, "mail.send_refused");
    CHECK_EQ_U64(test, sizeof(mail_recipient_blob), 104);
    CHECK_EQ_U64(test, sizeof(mail_send_wanted), 160);
    CHECK_EQ_U64(test, sizeof(mail_send_ended), 64);
    CHECK_EQ_U64(test, sizeof(mail_send_cancel), 24);
    CHECK_EQ_U64(test, sizeof(mail_reply_unsupported), 32);
    CHECK_EQ_U64(test, sizeof(mail_send_refused), 32);
}

static void t_mail_link_entries_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_THREAD_LINKED, 4147);
    CHECK_EQ_U64(test, MAIL_THREAD_UNLINKED, 4148);
    CHECK_EQ_U64(test, MAIL_LINK_VIEWED, 4149);
    CHECK_EQ_STR(test, mail_catalog.entries[51]->name, "mail.thread_linked");
    CHECK_EQ_STR(test, mail_catalog.entries[52]->name, "mail.thread_unlinked");
    CHECK_EQ_STR(test, mail_catalog.entries[53]->name, "mail.link_viewed");
    CHECK_EQ_U64(test, MAIL_IO_BLOB_STORED, 4155);
    CHECK_EQ_STR(test, mail_catalog.entries[59]->name, "io.blob_stored");
    CHECK_EQ_I64(test, mail_catalog.entries[51]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, mail_catalog.entries[52]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, mail_catalog.entries[53]->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, sizeof(mail_thread_linked), 32);
    CHECK_EQ_U64(test, offsetof(mail_thread_linked, linked_utc), 16);
    CHECK_EQ_U64(test, offsetof(mail_thread_linked, person_id), 24);
    CHECK_EQ_U64(test, offsetof(mail_thread_linked, linked_by), 28);
    CHECK_EQ_U64(test, sizeof(mail_thread_unlinked), 32);
    CHECK_EQ_U64(test, offsetof(mail_thread_unlinked, unlinked_utc), 16);
    CHECK_EQ_U64(test, offsetof(mail_thread_unlinked, person_id), 24);
    CHECK_EQ_U64(test, offsetof(mail_thread_unlinked, unlinked_by), 28);
    CHECK_EQ_U64(test, sizeof(mail_link_viewed), 40);
    CHECK_EQ_U64(test, MAIL_LINK_ACTION_NONE, 0);
    CHECK_EQ_U64(test, MAIL_LINK_ACTION_LINK, 1);
    CHECK_EQ_U64(test, MAIL_LINK_ACTION_UNLINK, 2);
    CHECK_EQ_U64(test, MAIL_INBOX_TOOL_LINK_THREAD_PERSON, 17);
    CHECK_EQ_U64(test, MAIL_INBOX_TOOL_UNLINK_THREAD_PERSON, 18);
    CHECK_EQ_U64(test, MAIL_LINK_REASON_MAX, 128);
}

static void t_mail_long_entries_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_REPLY_FAIL_TOO_LONG, 5);
    CHECK_EQ_U64(test, MAIL_REPLY_FAIL_WINDOW_CLOSED, 6);
    CHECK_EQ_U64(test, MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES, 128);
    CHECK_EQ_U64(test, MAIL_REPLY_FAILED_TOO_LONG, 4150);
    CHECK_EQ_U64(test, MAIL_RECIPIENT_BLOB_LONG, 4151);
    CHECK_EQ_U64(test, MAIL_SEND_WANTED_LONG, 4152);
    CHECK_EQ_U64(test, MAIL_REPLY_FAILED_WINDOW_CLOSED, 4153);
    CHECK_EQ_U64(test, MAIL_SEND_WANTED_PAGE, 4154);
    CHECK_EQ_STR(test, mail_catalog.entries[54]->name, "mail.reply_failed_too_long");
    CHECK_EQ_STR(test, mail_catalog.entries[55]->name, "mail.recipient_blob_long");
    CHECK_EQ_STR(test, mail_catalog.entries[56]->name, "mail.send_wanted_long");
    CHECK_EQ_STR(test, mail_catalog.entries[57]->name, "mail.reply_failed_window_closed");
    CHECK_EQ_STR(test, mail_catalog.entries[58]->name, "mail.send_wanted_page");
    CHECK_EQ_I64(test, mail_catalog.entries[54]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, mail_catalog.entries[55]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, mail_catalog.entries[56]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, mail_catalog.entries[57]->tail, EV_TAIL_NONE);
    CHECK_EQ_I64(test, mail_catalog.entries[58]->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, sizeof(mail_send_wanted_page), 168);
}


static void t_mail_waiting_summary_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_WAITING_SUMMARY, 4156);
    CHECK_EQ_U64(test, MAIL_WAITING_SUMMARY_BYTES, 16);
    CHECK_EQ_U64(test, MAIL_WAITING_MESSAGES_MAX, 1024);
    CHECK_EQ_U64(test, MAIL_WAITING_REPLIES_MAX, 256);
    CHECK_EQ_STR(test, mail_catalog.entries[60]->name, "mail.waiting_summary");
    CHECK_EQ_I64(test, mail_catalog.entries[60]->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, mail_catalog.entries[60]->tail_max_bytes, 0);
    CHECK_EQ_U64(test, sizeof(mail_waiting_summary), 16);
    CHECK_EQ_U64(test, offsetof(mail_waiting_summary, oldest_received_utc), 0);
    CHECK_EQ_U64(test, offsetof(mail_waiting_summary, waiting_count), 8);
    CHECK_EQ_U64(test, offsetof(mail_waiting_summary, replies_pending_count), 12);
}

static void t_mail_waiting_for_posting_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MAIL_WAITING_FOR_POSTING, 4157);
    CHECK_EQ_U64(test, MAIL_WAITING_FOR_POSTING_BYTES, 16);
    CHECK_EQ_STR(test, mail_catalog.entries[61]->name, "mail.waiting_for_posting");
    CHECK_EQ_I64(test, mail_catalog.entries[61]->tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, mail_catalog.entries[61]->tail_max_bytes, 0);
    CHECK_EQ_U64(test, sizeof(mail_waiting_for_posting), 16);
    CHECK_EQ_U64(test, offsetof(mail_waiting_for_posting, oldest_received_utc), 0);
    CHECK_EQ_U64(test, offsetof(mail_waiting_for_posting, waiting_count), 8);
    CHECK_EQ_U64(test, offsetof(mail_waiting_for_posting, replies_pending_count), 12);
}

CTEST_SUITE("mail_catalog",
            {"catalog_identity_and_counts_pinned", t_catalog_identity_and_counts_pinned},
            {"entry_kinds_and_names_pinned", t_entry_kinds_and_names_pinned},
            {"reply_entry_kinds_and_names_pinned", t_reply_entry_kinds_and_names_pinned},
            {"struct_sizes_and_offsets_pinned", t_struct_sizes_and_offsets_pinned},
            {"reply_struct_sizes_and_offsets_pinned", t_reply_struct_sizes_and_offsets_pinned},
            {"receive_window_struct_pinned", t_receive_window_struct_pinned},
            {"enums_and_limits_pinned", t_enums_and_limits_pinned},
            {"no_entry_carries_a_tail", t_no_entry_carries_a_tail},
            {"inbox_tool_kinds_and_structs_pinned", t_inbox_tool_kinds_and_structs_pinned},
            {"inbox_tool_table_pinned", t_inbox_tool_table_pinned},
            {"mail_actor_entries_pinned", t_mail_actor_entries_pinned},
            {"mail_link_entries_pinned", t_mail_link_entries_pinned},
            {"mail_long_entries_pinned", t_mail_long_entries_pinned},
            {"mail_waiting_summary_pinned", t_mail_waiting_summary_pinned},
            {"mail_waiting_for_posting_pinned", t_mail_waiting_for_posting_pinned})
