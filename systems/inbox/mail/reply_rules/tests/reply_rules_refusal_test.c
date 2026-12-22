#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/reply_rules/reply_rules.h"

static void reply_rules_refusal_fill_drafted(mail_reply_drafted *event) {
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

static void reply_rules_refusal_fill_revised(mail_reply_revised *event) {
    memset(event, 0, sizeof *event);
    memset(event->reply_id, 0x11, sizeof event->reply_id);
    memset(event->text_hash, 0x22, sizeof event->text_hash);
    event->revision = 2;
    event->text_bytes = 1048576;
    event->person = 3;
    event->author_kind = 1;
}

static void t_reply_rules_refusal_drafted_author_kind_zero_refused(ctest_t *test) {
    mail_reply_drafted event;
    mail_reply_drafted snapshot;
    reply_rules_refusal_fill_drafted(&event);
    event.author_kind = 0;
    event.person = 0;
    event.disclosure = 0;
    snapshot = event;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    CHECK_EQ_MEM(test, &event, sizeof event, &snapshot, sizeof snapshot);
}

static void t_reply_rules_refusal_drafted_author_kind_three_refused(ctest_t *test) {
    mail_reply_drafted event;
    mail_reply_drafted snapshot;
    reply_rules_refusal_fill_drafted(&event);
    event.author_kind = 3;
    event.person = 0;
    event.disclosure = 0;
    snapshot = event;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    CHECK_EQ_MEM(test, &event, sizeof event, &snapshot, sizeof snapshot);
}

static void t_reply_rules_refusal_drafted_person_kind_without_person_refused(ctest_t *test) {
    mail_reply_drafted event;
    mail_reply_drafted snapshot;
    reply_rules_refusal_fill_drafted(&event);
    event.author_kind = 1;
    event.person = 0;
    event.disclosure = 0;
    snapshot = event;
    CHECK(test, !mail_reply_valid_drafted_fields(&event));
    CHECK_EQ_MEM(test, &event, sizeof event, &snapshot, sizeof snapshot);
}

static void t_reply_rules_refusal_revised_author_kind_three_refused(ctest_t *test) {
    mail_reply_revised event;
    mail_reply_revised snapshot;
    reply_rules_refusal_fill_revised(&event);
    event.author_kind = 3;
    snapshot = event;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
    CHECK_EQ_MEM(test, &event, sizeof event, &snapshot, sizeof snapshot);
}

static void t_reply_rules_refusal_revised_model_kind_with_person_refused(ctest_t *test) {
    mail_reply_revised event;
    mail_reply_revised snapshot;
    reply_rules_refusal_fill_revised(&event);
    event.author_kind = 2;
    event.person = 1;
    snapshot = event;
    CHECK(test, !mail_reply_valid_revised_fields(&event, 1));
    CHECK_EQ_MEM(test, &event, sizeof event, &snapshot, sizeof snapshot);
}

static void t_reply_rules_refusal_editable_state_above_seven_refused(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(8, 0, 1), 9);
    CHECK_EQ_U64(test, mail_reply_check_editable_fields(255, 0, 1), 9);
}

static void t_reply_rules_refusal_approve_slot_state_above_seven_refused(ctest_t *test) {
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(8, 0, 0, 0), 9);
    CHECK_EQ_U64(test, mail_reply_check_approve_slot_fields(255, 0, 0, 0), 9);
}

static void t_reply_rules_refusal_closed_window_record_without_overrun(ctest_t *test) {
    int64_t storage[3] = {1111, 2222, 3333};
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(1, 1, 0, &storage[1]), 17);
    CHECK_EQ_I64(test, storage[0], 1111);
    CHECK_EQ_I64(test, storage[1], 1);
    CHECK_EQ_I64(test, storage[2], 3333);
}

static void t_reply_rules_refusal_closed_window_channel_without_overrun(ctest_t *test) {
    int64_t storage[3] = {1111, 2222, 3333};
    CHECK_EQ_U64(test, mail_reply_pick_closed_window(1, 0, 1, &storage[1]), 12);
    CHECK_EQ_I64(test, storage[0], 1111);
    CHECK_EQ_I64(test, storage[1], 1);
    CHECK_EQ_I64(test, storage[2], 3333);
}

static void t_reply_rules_refusal_effective_close_no_limit_without_write(ctest_t *test) {
    int64_t storage[3] = {1111, 2222, 3333};
    CHECK(test, !mail_reply_pick_effective_close(0, 0, &storage[1]));
    CHECK_EQ_I64(test, storage[0], 1111);
    CHECK_EQ_I64(test, storage[1], 2222);
    CHECK_EQ_I64(test, storage[2], 3333);
}

CTEST_SUITE("reply_rules_refusal",
            {"drafted_author_kind_zero_refused", t_reply_rules_refusal_drafted_author_kind_zero_refused},
            {"drafted_author_kind_three_refused", t_reply_rules_refusal_drafted_author_kind_three_refused},
            {"drafted_person_kind_without_person_refused",
             t_reply_rules_refusal_drafted_person_kind_without_person_refused},
            {"revised_author_kind_three_refused", t_reply_rules_refusal_revised_author_kind_three_refused},
            {"revised_model_kind_with_person_refused",
             t_reply_rules_refusal_revised_model_kind_with_person_refused},
            {"editable_state_above_seven_refused", t_reply_rules_refusal_editable_state_above_seven_refused},
            {"approve_slot_state_above_seven_refused",
             t_reply_rules_refusal_approve_slot_state_above_seven_refused},
            {"closed_window_record_without_overrun",
             t_reply_rules_refusal_closed_window_record_without_overrun},
            {"closed_window_channel_without_overrun",
             t_reply_rules_refusal_closed_window_channel_without_overrun},
            {"effective_close_no_limit_without_write",
             t_reply_rules_refusal_effective_close_no_limit_without_write})
