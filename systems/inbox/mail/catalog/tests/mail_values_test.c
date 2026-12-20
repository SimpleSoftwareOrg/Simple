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

CTEST_SUITE("mail_values",
            {"receive_message_bounds", t_receive_message_bounds},
            {"retention_bounds", t_retention_bounds},
            {"removed_and_rejected_bounds", t_removed_and_rejected_bounds},
            {"mark_and_state_changed_bounds", t_mark_and_state_changed_bounds},
            {"reply_request_and_fact_bounds", t_reply_request_and_fact_bounds},
            {"receive_window_bounds", t_receive_window_bounds})
