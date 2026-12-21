#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static void reply_rules_fold_fill_receive(mail_receive_message *event) {
    memset(event, 0, sizeof *event);
    memset(event->ext_id_hash, 0x11, sizeof event->ext_id_hash);
    memset(event->thread_key_hash, 0x22, sizeof event->thread_key_hash);
    memset(event->text_hash, 0x33, sizeof event->text_hash);
    memset(event->sender_hash, 0x44, sizeof event->sender_hash);
    event->text_bytes = 64;
    event->channel = 1;
}

static void reply_rules_fold_fill_drafted(mail_reply_drafted *event) {
    memset(event, 0, sizeof *event);
    memset(event->reply_id, 0x11, sizeof event->reply_id);
    memset(event->thread_id, 0x22, sizeof event->thread_id);
    memset(event->recipient_mark_hash, 0x33, sizeof event->recipient_mark_hash);
    memset(event->text_hash, 0x44, sizeof event->text_hash);
    event->text_bytes = 1048576;
    event->channel = 1;
    event->author_kind = 2;
    event->disclosure = 1;
}

static void reply_rules_fold_fill_revised(mail_reply_revised *event) {
    memset(event, 0, sizeof *event);
    memset(event->reply_id, 0x11, sizeof event->reply_id);
    memset(event->text_hash, 0x22, sizeof event->text_hash);
    event->revision = 2;
    event->text_bytes = 1048576;
    event->person = 3;
    event->author_kind = 1;
}

static void reply_rules_fold_fill_approved(mail_reply_approved *event) {
    memset(event, 0, sizeof *event);
    memset(event->reply_id, 0x11, sizeof event->reply_id);
    memset(event->approved_hash, 0x22, sizeof event->approved_hash);
    event->revision = 2;
    event->person = 4;
    event->disclosure = 1;
}

static void reply_rules_fold_fill_approve_matches(mail_reply_approve *event) {
    memset(event, 0, sizeof *event);
    memset(event->reply_id, 0x11, sizeof event->reply_id);
    memset(event->expected_hash, 0x22, sizeof event->expected_hash);
    event->revision = 2;
    event->person = 2;
}

static void t_reply_rules_fold_next_disclosure_version_edges(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_next_disclosure_version(0, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_next_disclosure_version(5, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_next_disclosure_version(0, 1, 1), 1);
    CHECK_EQ_U64(test, mail_reply_next_disclosure_version(5, 1, 1), 5);
    CHECK_EQ_U64(test, mail_reply_next_disclosure_version(0, 1, 0), 0);
}

static void t_reply_rules_fold_receive_accepts_and_refuses_fields(ctest_t *test) {
    mail_receive_message event;
    reply_rules_fold_fill_receive(&event);
    CHECK(test, mail_reply_valid_receive_fields(&event));
    event.reserved[0] = 1;
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    reply_rules_fold_fill_receive(&event);
    event.text_bytes = 1048577;
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    reply_rules_fold_fill_receive(&event);
    event.channel = 0;
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    event.channel = 17;
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    reply_rules_fold_fill_receive(&event);
    event.channel = 16;
    event.text_bytes = 1048576;
    CHECK(test, mail_reply_valid_receive_fields(&event));
}

static void t_reply_rules_fold_receive_refuses_zero_hashes(ctest_t *test) {
    mail_receive_message event;
    reply_rules_fold_fill_receive(&event);
    memset(event.ext_id_hash, 0, sizeof event.ext_id_hash);
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    reply_rules_fold_fill_receive(&event);
    memset(event.thread_key_hash, 0, sizeof event.thread_key_hash);
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    reply_rules_fold_fill_receive(&event);
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK(test, !mail_reply_valid_receive_fields(&event));
    reply_rules_fold_fill_receive(&event);
    memset(event.sender_hash, 0, sizeof event.sender_hash);
    CHECK(test, !mail_reply_valid_receive_fields(&event));
}

static void t_reply_rules_fold_drafted_accepts_and_refuses_fields(ctest_t *test) {
    mail_reply_drafted event;
    reply_rules_fold_fill_drafted(&event);
    CHECK(test, mail_reply_valid_drafted_fields(&event));
    event.reserved[0] = 1;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    event.text_bytes = 1048577;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    event.channel = 0;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    event.channel = 17;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    event.author_kind = 1;
    event.disclosure = 0;
    event.person = 3;
    event.channel = 16;
    event.text_bytes = 1048576;
    CHECK(test, mail_reply_valid_drafted_fields(&event));
}

static void t_reply_rules_fold_drafted_refuses_bad_author_and_disclosure(ctest_t *test) {
    mail_reply_drafted event;
    reply_rules_fold_fill_drafted(&event);
    event.disclosure = 0;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    event.author_kind = 1;
    event.disclosure = 1;
    event.person = 3;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    event.author_kind = 2;
    event.person = 1;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    memset(event.reply_id, 0, sizeof event.reply_id);
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    reply_rules_fold_fill_drafted(&event);
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
}

static void t_reply_rules_fold_editable_fields_edges(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(1, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(2, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(3, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(5, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(1, 1, 1), 9);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(6, 0, 1), 14);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(4, 0, 1), 9);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(7, 0, 1), 9);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(0, 0, 1), 0);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(1, 0, 4294967295U), 4);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(1, 0, 4294967294U), 0);
}

static void t_reply_rules_fold_approve_slot_fields_edges(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(1, 0, 0, 0), 0);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(5, 0, 1, 1), 0);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(2, 0, 1, 1), 9);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(3, 0, 0, 0), 9);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(1, 1, 0, 0), 9);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(1, 0, 1, 0), 4);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(1, 0, 0, 1), 4);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(6, 0, 0, 0), 14);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(4, 0, 0, 0), 9);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(7, 0, 0, 0), 9);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(0, 0, 0, 0), 9);
}

static void t_reply_rules_fold_approve_matches_edges(ctest_t *test) {
    mail_reply_approve event;
    reply_rules_fold_fill_approve_matches(&event);
    uint8_t text_hash[32];
    memset(text_hash, 0x22, sizeof text_hash);
    CHECK(test, mail_reply_approve_matches(&event, text_hash, 2));
    CHECK(test, !mail_reply_approve_matches(&event, text_hash, 3));
    CHECK(test, !mail_reply_approve_matches(&event, text_hash, 0));
    text_hash[0] = 0;
    CHECK(test, !mail_reply_approve_matches(&event, text_hash, 2));
    memset(text_hash, 0x22, sizeof text_hash);
    CHECK(test, mail_reply_approve_matches(&event, text_hash, 2));
}

static void t_reply_rules_fold_revised_fields_edges(ctest_t *test) {
    mail_reply_revised event;
    reply_rules_fold_fill_revised(&event);
    CHECK(test, mail_reply_valid_revised_fields(&event, 1));
    reply_rules_fold_fill_revised(&event);
    event.revision = 3;
    CHECK(test, mail_reply_valid_revised_fields(&event, 2));
    reply_rules_fold_fill_revised(&event);
    event.revision = 2;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 2));
    reply_rules_fold_fill_revised(&event);
    event.text_bytes = 1048577;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
    reply_rules_fold_fill_revised(&event);
    event.author_kind = 0;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
    reply_rules_fold_fill_revised(&event);
    event.person = 0;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
    reply_rules_fold_fill_revised(&event);
    memset(event.text_hash, 0, sizeof event.text_hash);
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
    reply_rules_fold_fill_revised(&event);
    event.reserved[0] = 1;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
}

static void t_reply_rules_fold_approved_fields_edges(ctest_t *test) {
    mail_reply_approved event;
    reply_rules_fold_fill_approved(&event);
    uint8_t text_hash[32];
    memset(text_hash, 0x22, sizeof text_hash);
    CHECK(test, mail_reply_valid_approved_fields(&event, text_hash, 2, 1));
    event.person = 0;
    CHECK(test, !mail_reply_valid_approved_fields(&event, text_hash, 2, 1));
    reply_rules_fold_fill_approved(&event);
    CHECK(test, !mail_reply_valid_approved_fields(&event, text_hash, 3, 1));
    CHECK(test, !mail_reply_valid_approved_fields(&event, text_hash, 2, 0));
    text_hash[0] = 0;
    CHECK(test, !mail_reply_valid_approved_fields(&event, text_hash, 2, 1));
    memset(text_hash, 0x22, sizeof text_hash);
    event.reserved[0] = 1;
    CHECK(test, !mail_reply_valid_approved_fields(&event, text_hash, 2, 1));
}

CTEST_SUITE("reply_rules_fold_fields",
            {"next_disclosure_version_edges", t_reply_rules_fold_next_disclosure_version_edges},
            {"receive_accepts_and_refuses_fields", t_reply_rules_fold_receive_accepts_and_refuses_fields},
            {"receive_refuses_zero_hashes", t_reply_rules_fold_receive_refuses_zero_hashes},
            {"drafted_accepts_and_refuses_fields", t_reply_rules_fold_drafted_accepts_and_refuses_fields},
            {"drafted_refuses_bad_author_and_disclosure",
             t_reply_rules_fold_drafted_refuses_bad_author_and_disclosure},
            {"editable_fields_edges", t_reply_rules_fold_editable_fields_edges},
            {"approve_slot_fields_edges", t_reply_rules_fold_approve_slot_fields_edges},
            {"approve_matches_edges", t_reply_rules_fold_approve_matches_edges},
            {"revised_fields_edges", t_reply_rules_fold_revised_fields_edges},
            {"approved_fields_edges", t_reply_rules_fold_approved_fields_edges})
