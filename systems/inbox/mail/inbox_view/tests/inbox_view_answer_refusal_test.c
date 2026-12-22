#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

enum {
    INBOX_VIEW_ANSWER_TAG = 0x53,
    INBOX_VIEW_ANSWER_MARK = 0xF6,
    INBOX_VIEW_ANSWER_HASH = 0x09,
    INBOX_VIEW_ANSWER_REPLY_TAG = 0x63,
    INBOX_VIEW_ANSWER_TEXT_BYTES = 24
};

static inbox_view_bench inbox_view_answer_b;
static char inbox_view_answer_text[2048];

static mail_inbox_answered inbox_view_answer_make(uint8_t action, uint8_t outcome, uint8_t reason, int64_t detail_utc) {
    mail_inbox_answered answer;
    memset(&answer, 0, sizeof answer);
    answer.call = (call_request){.ticket = {.conn = 9, .person = 1, .tool = 0, .caller = 1},
                                 .starts = 1, .address = {.system = 8, .slot = 1}};
    answer.action = action;
    answer.outcome = outcome;
    answer.reply_reason = reason;
    answer.detail_utc = detail_utc;
    return answer;
}

static void inbox_view_answer_expect(ctest_t *test, const mail_inbox_answered *answer,
                                     uint8_t is_error, const char *expected) {
    call_reply fixed;
    CHECK(test, inbox_view_bench_open(&inbox_view_answer_b));
    CHECK(test, inbox_view_bench_step(&inbox_view_answer_b, MAIL_INBOX_ANSWERED, answer, sizeof *answer));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_answer_b, &fixed, inbox_view_answer_text,
                                            sizeof inbox_view_answer_text));
    CHECK_EQ_U64(test, fixed.is_error, is_error);
    CHECK_EQ_U64(test, fixed.bytes, strlen(expected));
    CHECK_EQ_STR(test, inbox_view_answer_text, expected);
}

static bool inbox_view_answer_fold_swept_reply(uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t thread_key[MAIL_HASH_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_reply_drafted drafted = {.created_utc = 1769940000, .text_bytes = INBOX_VIEW_ANSWER_TEXT_BYTES,
                                  .person = 1, .channel = 3, .author_kind = MAIL_AUTHOR_PERSON};
    mail_message_removed removed = {.removed_utc = 1769940010, .channel = 3, .reason = MAIL_REMOVE_OPEN_RETENTION};
    evtest_event draft_event;
    evtest_event removed_event;
    memset(thread_key, INBOX_VIEW_ANSWER_TAG, sizeof thread_key);
    if (!inbox_view_bench_open(&inbox_view_answer_b)) return false;
    if (!inbox_view_bench_receive_msg(&inbox_view_answer_b, 3, INBOX_VIEW_ANSWER_TAG,
                                      INBOX_VIEW_ANSWER_TEXT_BYTES)) return false;
    if (!mail_messages_derive_thread_id(3, thread_key, thread_id)) return false;
    memset(reply_id, INBOX_VIEW_ANSWER_REPLY_TAG, MAIL_ID_BYTES);
    memcpy(drafted.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(drafted.thread_id, thread_id, MAIL_ID_BYTES);
    memset(drafted.recipient_mark_hash, INBOX_VIEW_ANSWER_MARK, MAIL_HASH_BYTES);
    memset(drafted.text_hash, INBOX_VIEW_ANSWER_HASH, MAIL_HASH_BYTES);
    draft_event = (evtest_event){.kind = MAIL_REPLY_DRAFTED, .len = sizeof drafted, .payload = &drafted,
                                 .time_us = inbox_view_answer_b.time_us, .stored = true};
    if (evtest_kit_fold(&inbox_view_answer_b.kit, &draft_event) != EVTEST_OK) return false;
    memcpy(removed.message_id, reply_id, MAIL_ID_BYTES);
    removed_event = (evtest_event){.kind = MAIL_MESSAGE_REMOVED, .len = sizeof removed, .payload = &removed,
                                   .time_us = inbox_view_answer_b.time_us, .stored = true};
    return evtest_kit_fold(&inbox_view_answer_b.kit, &removed_event) == EVTEST_OK;
}

static void t_inbox_view_outcome_not_found_answers_not_found(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_GET, MAIL_INBOX_OUTCOME_NOT_FOUND, 0, 0);
    inbox_view_answer_expect(test, &answer, 1U, "Not found: no such thread.\n");
}

static void t_inbox_view_outcome_refused_answers_caller_not_permitted(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_GET, MAIL_INBOX_OUTCOME_REFUSED, 0, 0);
    inbox_view_answer_expect(test, &answer, 1U, "Refused: caller not permitted.\n");
}

static void t_inbox_view_outcome_unknown_tool_answers_not_in_version(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_GET, MAIL_INBOX_OUTCOME_UNKNOWN_TOOL, 0, 0);
    inbox_view_answer_expect(test, &answer, 1U,
                             "Refused: this tool is not in the version of the server that runs now.\n");
}

static void t_inbox_view_outcome_broken_answers_not_available(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_GET, MAIL_INBOX_OUTCOME_BROKEN, 0, 0);
    inbox_view_answer_expect(test, &answer, 1U, "Failed: inbox is not available.\n");
}

static void t_inbox_view_outcome_invalid_no_reason_answers_invalid_argument(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_GET, MAIL_INBOX_OUTCOME_INVALID, 0, 0);
    inbox_view_answer_expect(test, &answer, 1U, "Refused: invalid argument.\n");
}

static void t_inbox_view_outcome_owner_only_uses_action_text(ctest_t *test) {
    static const char *const expected[] = {
        "Refused: owner access is required.\n",
        "Refused: owner access is required.\n",
        "Refused: owner access is required.\n",
        "Refused: owner access is required.\n",
        "Refused: owner access is required.\n",
        "Refused: owner access is required.\n",
        "Refused: owner access is required.\n",
        "Refused: only owners can rewrite a reply.\n",
        "Refused: only owners can approve a reply.\n",
        "Refused: only owners can withdraw a reply.\n",
        "Refused: only owners can resolve an unknown reply.\n",
        "Refused: only owners can read the audit.\n"};
    for (uint8_t action = 0; action <= MAIL_INBOX_ACTION_AUDIT; action++) {
        mail_inbox_answered answer = inbox_view_answer_make(action, MAIL_INBOX_OUTCOME_OWNER_ONLY, 0, 0);
        inbox_view_answer_expect(test, &answer, 1U, expected[action]);
    }
}

static void t_inbox_view_owner_only_unknown_action_uses_default(ctest_t *test) {
    CHECK_EQ_STR(test, inbox_view_owner_only_text(12U), "Refused: owner access is required.\n");
    CHECK_EQ_STR(test, inbox_view_owner_only_text(255U), "Refused: owner access is required.\n");
}

static void t_inbox_view_outcome_unchanged_with_reply_says_reply_exists(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_REPLY_APPROVE,
                                                        MAIL_INBOX_OUTCOME_UNCHANGED, 0, 0);
    memset(answer.reply_id, 0xAB, MAIL_ID_BYTES);
    inbox_view_answer_expect(test, &answer, 0U,
                             "Unchanged: reply abababababababababababababababab already exists.\n");
}

static void t_inbox_view_outcome_unchanged_without_reply_says_no_match(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_SEEN,
                                                        MAIL_INBOX_OUTCOME_UNCHANGED, 0, 0);
    inbox_view_answer_expect(test, &answer, 0U, "Unchanged: no matching messages to update.\n");
}

static void t_inbox_view_outcome_invalid_swept_reply_answers_swept_text(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    mail_inbox_answered answer;
    call_reply fixed;
    CHECK(test, inbox_view_answer_fold_swept_reply(reply_id));
    answer = inbox_view_answer_make(MAIL_INBOX_ACTION_REPLY_APPROVE, MAIL_INBOX_OUTCOME_INVALID,
                                    MAIL_REPLY_REJECT_BAD_TRANSITION, 0);
    memcpy(answer.reply_id, reply_id, MAIL_ID_BYTES);
    CHECK(test, inbox_view_bench_step(&inbox_view_answer_b, MAIL_INBOX_ANSWERED, &answer, sizeof answer));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_answer_b, &fixed, inbox_view_answer_text,
                                            sizeof inbox_view_answer_text));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK_EQ_STR(test, inbox_view_answer_text,
                 "The reply draft text has been swept by retention and cannot be approved.\n");
}

static void t_inbox_view_allowed_action_none_emits_no_reply(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_NONE,
                                                        MAIL_INBOX_OUTCOME_ALLOWED, 0, 0);
    call_reply fixed;
    CHECK(test, inbox_view_bench_open(&inbox_view_answer_b));
    CHECK(test, inbox_view_bench_step(&inbox_view_answer_b, MAIL_INBOX_ANSWERED, &answer, sizeof answer));
    CHECK_EQ_U64(test, evtest_output_count(&inbox_view_answer_b.kit.bench), 0);
    CHECK(test, !inbox_view_bench_last_reply(&inbox_view_answer_b, &fixed, inbox_view_answer_text,
                                             sizeof inbox_view_answer_text));
}

static void t_inbox_view_stored_outcome_zero_is_answered_as_unchanged(ctest_t *test) {
    mail_inbox_answered answer = inbox_view_answer_make(MAIL_INBOX_ACTION_GET, 0, 0, 0);
    call_reply fixed;
    CHECK(test, inbox_view_bench_open(&inbox_view_answer_b));
    CHECK(test, inbox_view_bench_step_stored(&inbox_view_answer_b, MAIL_INBOX_ANSWERED, &answer, sizeof answer));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_answer_b, &fixed, inbox_view_answer_text,
                                            sizeof inbox_view_answer_text));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_STR(test, inbox_view_answer_text, "Unchanged: no matching messages to update.\n");
}

CTEST_SUITE("inbox_view_answer_refusal",
            {"inbox_view_outcome_not_found_answers_not_found",
             t_inbox_view_outcome_not_found_answers_not_found},
            {"inbox_view_outcome_refused_answers_caller_not_permitted",
             t_inbox_view_outcome_refused_answers_caller_not_permitted},
            {"inbox_view_outcome_unknown_tool_answers_not_in_version",
             t_inbox_view_outcome_unknown_tool_answers_not_in_version},
            {"inbox_view_outcome_broken_answers_not_available",
             t_inbox_view_outcome_broken_answers_not_available},
            {"inbox_view_outcome_invalid_no_reason_answers_invalid_argument",
             t_inbox_view_outcome_invalid_no_reason_answers_invalid_argument},
            {"inbox_view_outcome_owner_only_uses_action_text", t_inbox_view_outcome_owner_only_uses_action_text},
            {"inbox_view_owner_only_unknown_action_uses_default",
             t_inbox_view_owner_only_unknown_action_uses_default},
            {"inbox_view_outcome_unchanged_with_reply_says_reply_exists",
             t_inbox_view_outcome_unchanged_with_reply_says_reply_exists},
            {"inbox_view_outcome_unchanged_without_reply_says_no_match",
             t_inbox_view_outcome_unchanged_without_reply_says_no_match},
            {"inbox_view_outcome_invalid_swept_reply_answers_swept_text",
             t_inbox_view_outcome_invalid_swept_reply_answers_swept_text},
            {"inbox_view_allowed_action_none_emits_no_reply", t_inbox_view_allowed_action_none_emits_no_reply},
            {"inbox_view_stored_outcome_zero_is_answered_as_unchanged",
             t_inbox_view_stored_outcome_zero_is_answered_as_unchanged})
