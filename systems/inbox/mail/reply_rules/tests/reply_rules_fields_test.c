#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static mail_reply_draft reply_rules_fields_valid_draft(void) {
    mail_reply_draft event;
    memset(&event, 0, sizeof event);
    memset(event.thread_id, 0x11, sizeof event.thread_id);
    memset(event.text_hash, 0x22, sizeof event.text_hash);
    memset(event.nonce, 0x33, sizeof event.nonce);
    event.text_bytes = 1048576;
    event.author_kind = 1;
    event.person = 3;
    return event;
}

static mail_reply_edit reply_rules_fields_valid_edit(void) {
    mail_reply_edit event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x11, sizeof event.reply_id);
    memset(event.text_hash, 0x22, sizeof event.text_hash);
    event.text_bytes = 1048576;
    event.author_kind = 1;
    event.person = 3;
    return event;
}

static mail_reply_rewrite reply_rules_fields_valid_rewrite(void) {
    mail_reply_rewrite event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x11, sizeof event.reply_id);
    memset(event.text_hash, 0x22, sizeof event.text_hash);
    event.text_bytes = 1048576;
    event.person = 4;
    return event;
}

static mail_reply_approve reply_rules_fields_valid_approve(void) {
    mail_reply_approve event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x11, sizeof event.reply_id);
    memset(event.expected_hash, 0x22, sizeof event.expected_hash);
    event.revision = 1;
    event.person = 2;
    return event;
}

static void t_reply_rules_fields_draft_accepts_and_refuses_input(ctest_t *test) {
    mail_reply_draft event = reply_rules_fields_valid_draft();
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 4);
    event = reply_rules_fields_valid_draft();
    event.text_bytes = 1048577;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 4);
    event = reply_rules_fields_valid_draft();
    memset(event.thread_id, 0, sizeof event.thread_id);
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 3);
    event = reply_rules_fields_valid_draft();
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 5);
    event = reply_rules_fields_valid_draft();
    memset(event.nonce, 0, sizeof event.nonce);
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 4);
}

static void t_reply_rules_fields_draft_author_edges(ctest_t *test) {
    mail_reply_draft event = reply_rules_fields_valid_draft();
    event.author_kind = 0;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 7);
    event.author_kind = 3;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 7);
    event = reply_rules_fields_valid_draft();
    event.author_kind = 1;
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 8);
    event = reply_rules_fields_valid_draft();
    event.author_kind = 2;
    event.person = 1;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 8);
    event = reply_rules_fields_valid_draft();
    event.author_kind = 2;
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_draft_fields(&event), 0);
}

static void t_reply_rules_fields_edit_accepts_and_refuses_input(ctest_t *test) {
    mail_reply_edit event = reply_rules_fields_valid_edit();
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 4);
    event = reply_rules_fields_valid_edit();
    event.text_bytes = 1048577;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 4);
    event = reply_rules_fields_valid_edit();
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 5);
    event = reply_rules_fields_valid_edit();
    event.author_kind = 0;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 7);
    event = reply_rules_fields_valid_edit();
    event.author_kind = 2;
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 0);
}

static void t_reply_rules_fields_edit_author_edges(ctest_t *test) {
    mail_reply_edit event = reply_rules_fields_valid_edit();
    event.author_kind = 1;
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 8);
    event = reply_rules_fields_valid_edit();
    event.author_kind = 2;
    event.person = 1;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 8);
    event = reply_rules_fields_valid_edit();
    event.author_kind = 3;
    CHECK_EQ_U64(test, mail_reply_check_edit_fields(&event), 7);
}

static void t_reply_rules_fields_rewrite_edges(ctest_t *test) {
    mail_reply_rewrite event = reply_rules_fields_valid_rewrite();
    CHECK_EQ_U64(test, mail_reply_check_rewrite_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_rewrite_fields(&event), 4);
    event = reply_rules_fields_valid_rewrite();
    event.text_bytes = 1048577;
    CHECK_EQ_U64(test, mail_reply_check_rewrite_fields(&event), 4);
    event = reply_rules_fields_valid_rewrite();
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_rewrite_fields(&event), 8);
    event = reply_rules_fields_valid_rewrite();
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK_EQ_U64(test, mail_reply_check_rewrite_fields(&event), 5);
}

static void t_reply_rules_fields_approve_edges(ctest_t *test) {
    mail_reply_approve event = reply_rules_fields_valid_approve();
    CHECK_EQ_U64(test, mail_reply_check_approve_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_approve_fields(&event), 4);
    event = reply_rules_fields_valid_approve();
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_approve_fields(&event), 8);
    event = reply_rules_fields_valid_approve();
    event.revision = 0;
    CHECK_EQ_U64(test, mail_reply_check_approve_fields(&event), 4);
}

static void t_reply_rules_fields_withdraw_edges(ctest_t *test) {
    mail_reply_withdraw event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x11, sizeof event.reply_id);
    event.person = 2;
    CHECK_EQ_U64(test, mail_reply_check_withdraw_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_withdraw_fields(&event), 4);
    memset(&event, 0, sizeof event);
    CHECK_EQ_U64(test, mail_reply_check_withdraw_fields(&event), 8);
}

static void t_reply_rules_fields_resolve_edges(ctest_t *test) {
    mail_reply_resolve_unknown event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x11, sizeof event.reply_id);
    event.person = 2;
    event.resolution = 1;
    CHECK_EQ_U64(test, mail_reply_check_resolve_fields(&event), 0);
    event.resolution = 2;
    CHECK_EQ_U64(test, mail_reply_check_resolve_fields(&event), 0);
    event.resolution = 0;
    CHECK_EQ_U64(test, mail_reply_check_resolve_fields(&event), 4);
    event.resolution = 3;
    CHECK_EQ_U64(test, mail_reply_check_resolve_fields(&event), 4);
    event.resolution = 1;
    event.person = 0;
    CHECK_EQ_U64(test, mail_reply_check_resolve_fields(&event), 8);
    event.person = 2;
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_resolve_fields(&event), 4);
}

static void t_reply_rules_fields_window_set_edges(ctest_t *test) {
    mail_answer_window_set event;
    memset(&event, 0, sizeof event);
    event.channel = 1;
    event.window_s = 31536000;
    CHECK_EQ_U64(test, mail_reply_check_window_set_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_window_set_fields(&event), 4);
    memset(&event, 0, sizeof event);
    event.channel = 0;
    CHECK_EQ_U64(test, mail_reply_check_window_set_fields(&event), 6);
    event.channel = 17;
    CHECK_EQ_U64(test, mail_reply_check_window_set_fields(&event), 6);
    event.channel = 16;
    CHECK_EQ_U64(test, mail_reply_check_window_set_fields(&event), 0);
    event.window_s = 31536001;
    CHECK_EQ_U64(test, mail_reply_check_window_set_fields(&event), 15);
}

static void t_reply_rules_fields_sent_edges(ctest_t *test) {
    mail_reply_sent event;
    memset(&event, 0, sizeof event);
    memset(event.reply_id, 0x11, sizeof event.reply_id);
    memset(event.far_id_hash, 0x22, sizeof event.far_id_hash);
    CHECK_EQ_U64(test, mail_reply_check_sent_fields(&event), 0);
    event.reserved[0] = 1;
    CHECK_EQ_U64(test, mail_reply_check_sent_fields(&event), 4);
    memset(&event, 0, sizeof event);
    CHECK_EQ_U64(test, mail_reply_check_sent_fields(&event), 5);
}

CTEST_SUITE("reply_rules_fields",
            {"draft_accepts_and_refuses_input", t_reply_rules_fields_draft_accepts_and_refuses_input},
            {"draft_author_edges", t_reply_rules_fields_draft_author_edges},
            {"edit_accepts_and_refuses_input", t_reply_rules_fields_edit_accepts_and_refuses_input},
            {"edit_author_edges", t_reply_rules_fields_edit_author_edges},
            {"rewrite_edges", t_reply_rules_fields_rewrite_edges},
            {"approve_edges", t_reply_rules_fields_approve_edges},
            {"withdraw_edges", t_reply_rules_fields_withdraw_edges},
            {"resolve_edges", t_reply_rules_fields_resolve_edges},
            {"window_set_edges", t_reply_rules_fields_window_set_edges},
            {"sent_edges", t_reply_rules_fields_sent_edges})
