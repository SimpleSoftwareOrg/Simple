#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"

static void t_receive_message_bounds(ctest_t *test) {
    mail_receive_message item;
    unsigned char buffer[MAIL_RECEIVE_MESSAGE_BYTES];
    memset(&item, 0, sizeof item);
    item.channel = 1;
    item.text_bytes = 1048576;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_message_entry, buffer, sizeof buffer), EVCAT_VALID);
    item.channel = 0;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_message_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.channel = 17;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_message_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.channel = 1;
    item.text_bytes = 1048577;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_message_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
}

static void t_retention_bounds(ctest_t *test) {
    mail_retention_set item = {.open_days = 30, .closed_days = 7, .channel = 1};
    unsigned char buffer[MAIL_RETENTION_SET_BYTES];
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_retention_set_entry, buffer, sizeof buffer), EVCAT_VALID);
    item.open_days = 0;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_retention_set_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.open_days = 366;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_retention_set_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.open_days = 30;
    item.closed_days = 366;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_retention_set_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
}

static void t_removed_and_rejected_bounds(ctest_t *test) {
    mail_message_removed removed = {.channel = 16, .reason = 2};
    mail_rejected rejected = {.reason = 7};
    unsigned char buffer[MAIL_MESSAGE_REMOVED_BYTES];
    memcpy(buffer, &removed, sizeof removed);
    CHECK_EQ_I64(test, evcat_values(&mail_message_removed_entry, buffer, sizeof removed), EVCAT_VALID);
    removed.reason = 3;
    memcpy(buffer, &removed, sizeof removed);
    CHECK_EQ_I64(test, evcat_values(&mail_message_removed_entry, buffer, sizeof removed), EVCAT_OUT_OF_RANGE);
    removed.reason = 1;
    removed.reserved[0] = 1;
    memcpy(buffer, &removed, sizeof removed);
    CHECK_EQ_I64(test, evcat_layout(&mail_message_removed_entry, buffer, sizeof removed), EVCAT_NOT_ZERO);
    memcpy(buffer, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&mail_rejected_entry, buffer, sizeof rejected), EVCAT_VALID);
    rejected.reason = 0;
    memcpy(buffer, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&mail_rejected_entry, buffer, sizeof rejected), EVCAT_OUT_OF_RANGE);
}

static void t_mark_and_state_changed_bounds(ctest_t *test) {
    mail_mark_state mark = {.person = 1};
    mail_state_changed changed = {.person = 1, .channel = 1};
    unsigned char buffer[MAIL_STATE_CHANGED_BYTES];
    memcpy(buffer, &mark, sizeof mark);
    CHECK_EQ_I64(test, evcat_values(&mail_mark_seen_entry, buffer, sizeof mark), EVCAT_VALID);
    mark.person = 0;
    memcpy(buffer, &mark, sizeof mark);
    CHECK_EQ_I64(test, evcat_values(&mail_mark_seen_entry, buffer, sizeof mark), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &changed, sizeof changed);
    CHECK_EQ_I64(test, evcat_values(&mail_message_seen_entry, buffer, sizeof changed), EVCAT_VALID);
    changed.channel = 0;
    memcpy(buffer, &changed, sizeof changed);
    CHECK_EQ_I64(test, evcat_values(&mail_message_seen_entry, buffer, sizeof changed), EVCAT_OUT_OF_RANGE);
}

static void t_reply_request_and_fact_bounds(ctest_t *test) {
    mail_reply_draft draft = {.text_bytes = 128, .author_kind = 2};
    mail_reply_approve approve = {.revision = 1, .person = 1};
    mail_answer_window_set window = {.window_s = 86400, .channel = 1};
    mail_reply_rejected rejected = {.reason = 17};
    unsigned char buffer[MAIL_REPLY_DRAFT_BYTES];
    memcpy(buffer, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_draft_entry, buffer, sizeof draft), EVCAT_VALID);
    draft.author_kind = 3;
    memcpy(buffer, &draft, sizeof draft);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_draft_entry, buffer, sizeof draft), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &approve, sizeof approve);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_approve_entry, buffer, sizeof approve), EVCAT_VALID);
    approve.person = 0;
    memcpy(buffer, &approve, sizeof approve);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_approve_entry, buffer, sizeof approve), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &window, sizeof window);
    CHECK_EQ_I64(test, evcat_values(&mail_set_answer_window_entry, buffer, sizeof window), EVCAT_VALID);
    window.window_s = 31536001;
    memcpy(buffer, &window, sizeof window);
    CHECK_EQ_I64(test, evcat_values(&mail_set_answer_window_entry, buffer, sizeof window), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_rejected_entry, buffer, sizeof rejected), EVCAT_VALID);
    rejected.reason = 18;
    memcpy(buffer, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_rejected_entry, buffer, sizeof rejected), EVCAT_OUT_OF_RANGE);
}

static void t_receive_window_bounds(ctest_t *test) {
    mail_receive_window item;
    unsigned char buffer[MAIL_RECEIVE_WINDOW_BYTES];
    memset(&item, 0, sizeof item);
    item.window_closes_utc = 1;
    item.channel = 1;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_window_entry, buffer, sizeof buffer), EVCAT_VALID);
    item.window_closes_utc = 0;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_window_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.window_closes_utc = 100;
    item.channel = 17;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_receive_window_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
}

static void t_reply_failed_too_long_bounds(ctest_t *test) {
    mail_reply_failed failed = {.failed_utc = 100, .reason = 5};
    unsigned char buffer[MAIL_REPLY_FAILED_BYTES];
    memcpy(buffer, &failed, sizeof failed);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_failed_too_long_entry, buffer, sizeof failed), EVCAT_VALID);
    failed.reason = 4;
    memcpy(buffer, &failed, sizeof failed);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_failed_too_long_entry, buffer, sizeof failed), EVCAT_OUT_OF_RANGE);
}

static void t_reply_failed_window_closed_and_page_wanted_bounds(ctest_t *test) {
    mail_reply_failed failed = {.failed_utc = 100, .reason = 6};
    mail_send_wanted_page page = {.send_seq = 1, .window_closes_utc = 1769943600, .revision = 1,
                                  .text_bytes = 10, .recipient_blob_bytes = 10, .approved_by = 1,
                                  .channel = 3};
    unsigned char buffer[MAIL_SEND_WANTED_PAGE_BYTES];
    memset(&page.reply_id, 1, MAIL_ID_BYTES);
    memset(&page.thread_id, 2, MAIL_ID_BYTES);
    memset(page.recipient_blob_hash, 3, MAIL_HASH_BYTES);
    memset(page.text_hash, 4, MAIL_HASH_BYTES);
    memset(page.recipient_mark_hash, 5, MAIL_HASH_BYTES);
    memcpy(buffer, &failed, sizeof failed);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_failed_window_closed_entry, buffer, sizeof failed), EVCAT_VALID);
    failed.reason = 5;
    memcpy(buffer, &failed, sizeof failed);
    CHECK_EQ_I64(test, evcat_values(&mail_reply_failed_window_closed_entry, buffer, sizeof failed),
                 EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &page, sizeof page);
    CHECK_EQ_I64(test, evcat_values(&mail_send_wanted_page_entry, buffer, sizeof page), EVCAT_VALID);
    page.channel = 17;
    memcpy(buffer, &page, sizeof page);
    CHECK_EQ_I64(test, evcat_values(&mail_send_wanted_page_entry, buffer, sizeof page), EVCAT_OUT_OF_RANGE);
}

static void t_inbox_access_and_audit_bounds(ctest_t *test) {
    mail_access_set access = {.person = 1, .enabled = 1};
    mail_thread_erased erased = {.person = 1};
    mail_inbox_viewed viewed = {.action = 11, .outcome = 4, .caller = 1};
    mail_inbox_answered answered = {.call = {.ticket = {.tool = 10, .caller = 1},
                                             .address = {.system = 8, .slot = 1}},
                                    .offset = 2048, .action = 11, .outcome = 8,
                                    .reply_reason = 17, .audit_show = 2,
                                    .audit_filter_action = 11, .audit_filter_flags = 7};
    unsigned char buffer[MAIL_INBOX_ANSWERED_BYTES];
    memcpy(buffer, &access, sizeof access);
    CHECK_EQ_I64(test, evcat_values(&mail_access_set_entry, buffer, sizeof access), EVCAT_VALID);
    access.enabled = 2;
    memcpy(buffer, &access, sizeof access);
    CHECK_EQ_I64(test, evcat_values(&mail_access_set_entry, buffer, sizeof access), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &erased, sizeof erased);
    CHECK_EQ_I64(test, evcat_values(&mail_thread_erased_entry, buffer, sizeof erased), EVCAT_VALID);
    memcpy(buffer, &viewed, sizeof viewed);
    CHECK_EQ_I64(test, evcat_values(&mail_inbox_viewed_entry, buffer, sizeof viewed), EVCAT_VALID);
    viewed.outcome = 5;
    memcpy(buffer, &viewed, sizeof viewed);
    CHECK_EQ_I64(test, evcat_values(&mail_inbox_viewed_entry, buffer, sizeof viewed), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &answered, sizeof answered);
    CHECK_EQ_I64(test, evcat_values(&mail_inbox_answered_entry, buffer, sizeof answered), EVCAT_VALID);
    answered.offset = 2049;
    memcpy(buffer, &answered, sizeof answered);
    CHECK_EQ_I64(test, evcat_values(&mail_inbox_answered_entry, buffer, sizeof answered), EVCAT_OUT_OF_RANGE);
}

static void t_mail_link_bounds(ctest_t *test) {
    mail_thread_linked linked = {.linked_utc = 100, .person_id = 1, .linked_by = 1};
    mail_thread_unlinked unlinked = {.unlinked_utc = 100, .person_id = 1, .unlinked_by = 1};
    mail_link_viewed viewed = {.action = 2, .outcome = 4, .caller = 1};
    unsigned char buffer[MAIL_LINK_VIEWED_BYTES];
    memcpy(buffer, &linked, sizeof linked);
    CHECK_EQ_I64(test, evcat_values(&mail_thread_linked_entry, buffer, sizeof linked), EVCAT_VALID);
    linked.person_id = 0;
    memcpy(buffer, &linked, sizeof linked);
    CHECK_EQ_I64(test, evcat_values(&mail_thread_linked_entry, buffer, sizeof linked), EVCAT_OUT_OF_RANGE);
    linked.person_id = 1;
    linked.linked_by = 0;
    memcpy(buffer, &linked, sizeof linked);
    CHECK_EQ_I64(test, evcat_values(&mail_thread_linked_entry, buffer, sizeof linked), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &unlinked, sizeof unlinked);
    CHECK_EQ_I64(test, evcat_values(&mail_thread_unlinked_entry, buffer, sizeof unlinked), EVCAT_VALID);
    unlinked.unlinked_by = 0;
    memcpy(buffer, &unlinked, sizeof unlinked);
    CHECK_EQ_I64(test, evcat_values(&mail_thread_unlinked_entry, buffer, sizeof unlinked), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &viewed, sizeof viewed);
    CHECK_EQ_I64(test, evcat_values(&mail_link_viewed_entry, buffer, sizeof viewed), EVCAT_VALID);
    viewed.action = 3;
    memcpy(buffer, &viewed, sizeof viewed);
    CHECK_EQ_I64(test, evcat_values(&mail_link_viewed_entry, buffer, sizeof viewed), EVCAT_OUT_OF_RANGE);
    viewed.action = 1;
    viewed.reserved[0] = 1;
    memcpy(buffer, &viewed, sizeof viewed);
    CHECK_EQ_I64(test, evcat_layout(&mail_link_viewed_entry, buffer, sizeof viewed), EVCAT_NOT_ZERO);
}


static void t_waiting_summary_bounds(ctest_t *test) {
    mail_waiting_summary item = {.oldest_received_utc = 1769940005, .waiting_count = 1024,
                                 .replies_pending_count = 256};
    unsigned char buffer[MAIL_WAITING_SUMMARY_BYTES];
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_waiting_summary_entry, buffer, sizeof buffer), EVCAT_VALID);
    item.waiting_count = 1025;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_waiting_summary_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.waiting_count = 0;
    item.replies_pending_count = 257;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_waiting_summary_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
}

static void t_waiting_for_posting_bounds(ctest_t *test) {
    mail_waiting_for_posting item = {.oldest_received_utc = 1769940005, .waiting_count = 1024,
                                     .replies_pending_count = 256};
    unsigned char buffer[MAIL_WAITING_FOR_POSTING_BYTES];
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_waiting_for_posting_entry, buffer, sizeof buffer), EVCAT_VALID);
    item.waiting_count = 1025;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_waiting_for_posting_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.waiting_count = 0;
    item.replies_pending_count = 257;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&mail_waiting_for_posting_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("mail_values",
            {"receive_message_bounds", t_receive_message_bounds},
            {"retention_bounds", t_retention_bounds},
            {"removed_and_rejected_bounds", t_removed_and_rejected_bounds},
            {"mark_and_state_changed_bounds", t_mark_and_state_changed_bounds},
            {"reply_request_and_fact_bounds", t_reply_request_and_fact_bounds},
            {"reply_failed_too_long_bounds", t_reply_failed_too_long_bounds},
            {"reply_failed_window_closed_and_page_wanted_bounds",
             t_reply_failed_window_closed_and_page_wanted_bounds},
            {"receive_window_bounds", t_receive_window_bounds},
            {"inbox_access_and_audit_bounds", t_inbox_access_and_audit_bounds},
            {"mail_link_bounds", t_mail_link_bounds},
            {"waiting_summary_bounds", t_waiting_summary_bounds},
            {"waiting_for_posting_bounds", t_waiting_for_posting_bounds})
