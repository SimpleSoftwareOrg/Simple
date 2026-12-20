#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_ask/tests/inbox_ask_bench.h"

static inbox_ask_bench inbox_ask_rep_b;
static char inbox_ask_rep_args[256];
static char inbox_ask_rep_text[256];

static void inbox_ask_rep_format_draft(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                       uint8_t hash_byte, char *out) {
    char th_hex[33];
    char nonce_hex[33];
    char hash_hex[65];
    uint8_t nonce[MAIL_ID_BYTES];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(nonce, nonce_byte, sizeof nonce);
    memset(hash, hash_byte, sizeof hash);
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, th_hex);
    inbox_ask_bench_hex(nonce, MAIL_ID_BYTES, nonce_hex);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    strcpy(out, "{\"thread_id\":\"");
    strcat(out, th_hex);
    strcat(out, "\",\"nonce\":\"");
    strcat(out, nonce_hex);
    strcat(out, "\",\"text_blob\":{\"hash\":\"");
    strcat(out, hash_hex);
    strcat(out, "\",\"bytes\":40}}");
}

static void inbox_ask_rep_format_approve(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte,
                                         const char *rev, char *out) {
    char rep_hex[33];
    char hash_hex[65];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(hash, hash_byte, sizeof hash);
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, rep_hex);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, rep_hex);
    strcat(out, "\",\"expected_hash\":\"");
    strcat(out, hash_hex);
    strcat(out, "\",\"revision\":");
    strcat(out, rev);
    strcat(out, "}");
}

static bool inbox_ask_rep_seed(uint8_t thread_id[MAIL_ID_BYTES]) {
    if (!inbox_ask_bench_open(&inbox_ask_rep_b)) return false;
    if (!inbox_ask_bench_seed_owner(&inbox_ask_rep_b, "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_rep_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    if (!inbox_ask_bench_add_person(&inbox_ask_rep_b, 3, "Resp", "resp-fake@example.invalid")) return false;
    if (!inbox_ask_bench_receive(&inbox_ask_rep_b, 1, 0x51, thread_id)) return false;
    return inbox_ask_bench_grant(&inbox_ask_rep_b, 3, thread_id, 1);
}

static void inbox_ask_rep_format_rewrite(const uint8_t reply_id[MAIL_ID_BYTES], uint8_t hash_byte, char *out) {
    char rep_hex[33];
    char hash_hex[65];
    uint8_t hash[MAIL_HASH_BYTES];
    memset(hash, hash_byte, sizeof hash);
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, rep_hex);
    inbox_ask_bench_hex(hash, MAIL_HASH_BYTES, hash_hex);
    strcpy(out, "{\"reply_id\":\"");
    strcat(out, rep_hex);
    strcat(out, "\",\"text_blob\":{\"hash\":\"");
    strcat(out, hash_hex);
    strcat(out, "\",\"bytes\":42}}");
}

static bool inbox_ask_rep_reply_id(const uint8_t thread_id[MAIL_ID_BYTES], uint8_t nonce_byte,
                                   uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t nonce[MAIL_ID_BYTES];
    memset(nonce, nonce_byte, sizeof nonce);
    return mail_replies_derive_id(thread_id, nonce, reply_id);
}

static void t_inbox_ask_model_draft_disclosure_and_rewrite_flow(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t reply_id[MAIL_ID_BYTES];
    call_reply fixed;
    const mail_reply_slot *slot;
    CHECK(test, inbox_ask_rep_seed(thread_id));
    CHECK(test, inbox_ask_rep_reply_id(thread_id, 0x12, reply_id));
    inbox_ask_rep_format_draft(thread_id, 0x12, 0xaa, inbox_ask_rep_args);
    CHECK(test, inbox_ask_bench_call(1, 3, 5, inbox_ask_rep_args));
    slot = mail_replies_find(inbox_ask_bench_replies(&inbox_ask_rep_b), reply_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->author_kind, 2);
    CHECK_EQ_U64(test, slot->author_person, 0);
    inbox_ask_rep_format_approve(reply_id, 0xaa, "1", inbox_ask_rep_args);
    CHECK(test, inbox_ask_bench_call(1, 3, 7, inbox_ask_rep_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_rep_text, sizeof inbox_ask_rep_text));
    CHECK_EQ_STR(test, inbox_ask_rep_text, "Refused: only owners can approve a reply.\n");
    inbox_ask_rep_format_rewrite(reply_id, 0xbb, inbox_ask_rep_args);
    CHECK(test, inbox_ask_bench_call(1, 1, 6, inbox_ask_rep_args));
    slot = mail_replies_find(inbox_ask_bench_replies(&inbox_ask_rep_b), reply_id);
    CHECK_EQ_U64(test, slot->disclosure, 1);
    CHECK_EQ_U64(test, slot->disclosure_version, 1);
    CHECK_EQ_U64(test, slot->revision, 2);
}

static bool inbox_ask_rep_seed_window(uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_answer_window_set win = {.window_s = 60, .channel = 1};
    if (!inbox_ask_rep_seed(thread_id)) return false;
    if (!inbox_ask_bench_step(&inbox_ask_rep_b, MAIL_SET_ANSWER_WINDOW, &win, sizeof win)) return false;
    if (!inbox_ask_rep_reply_id(thread_id, 0x34, reply_id)) return false;
    inbox_ask_rep_format_draft(thread_id, 0x34, 0xcc, inbox_ask_rep_args);
    return inbox_ask_bench_call(1, 1, 4, inbox_ask_rep_args);
}

static void t_inbox_ask_approve_refusals_and_ready_emit(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    call_reply fixed;
    CHECK(test, inbox_ask_rep_seed_window(reply_id));
    inbox_ask_rep_format_approve(reply_id, 0xdd, "1", inbox_ask_rep_args);
    CHECK(test, inbox_ask_bench_call(1, 1, 7, inbox_ask_rep_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_rep_text, sizeof inbox_ask_rep_text));
    CHECK_EQ_STR(test, inbox_ask_rep_text, "The approved hash or revision does not match the current draft.\n");
    inbox_ask_rep_b.time_us += 60000000LL;
    inbox_ask_rep_format_approve(reply_id, 0xcc, "1", inbox_ask_rep_args);
    CHECK(test, inbox_ask_bench_call(1, 1, 7, inbox_ask_rep_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_rep_text, sizeof inbox_ask_rep_text));
    CHECK(test, strstr(inbox_ask_rep_text,
                       "The channel answer window for this thread has already closed (closed at ") != NULL);
    inbox_ask_rep_b.time_us -= 30000000LL;
    CHECK(test, inbox_ask_bench_call(1, 1, 7, inbox_ask_rep_args));
    CHECK_EQ_U64(test, inbox_ask_bench_count_kind(MAIL_REPLY_READY), 1);
}

static bool inbox_ask_rep_make_unknown(uint8_t reply_id[MAIL_ID_BYTES]) {
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_reply_unknown unk = {.unknown_utc = 1769940000, .reason = 3};
    if (!inbox_ask_rep_seed(thread_id) || !inbox_ask_rep_reply_id(thread_id, 0x56, reply_id)) return false;
    inbox_ask_rep_format_draft(thread_id, 0x56, 0xee, inbox_ask_rep_args);
    if (!inbox_ask_bench_call(1, 1, 4, inbox_ask_rep_args)) return false;
    inbox_ask_rep_format_approve(reply_id, 0xee, "1", inbox_ask_rep_args);
    if (!inbox_ask_bench_call(1, 1, 7, inbox_ask_rep_args)) return false;
    memcpy(unk.reply_id, reply_id, MAIL_ID_BYTES);
    return inbox_ask_bench_step(&inbox_ask_rep_b, MAIL_REPLY_UNKNOWN, &unk, sizeof unk);
}

static void t_inbox_ask_withdraw_and_resolve_unknown(ctest_t *test) {
    uint8_t reply_id[MAIL_ID_BYTES];
    char rep_hex[33];
    call_reply fixed;
    CHECK(test, inbox_ask_rep_make_unknown(reply_id));
    inbox_ask_bench_hex(reply_id, MAIL_ID_BYTES, rep_hex);
    strcpy(inbox_ask_rep_args, "{\"reply_id\":\"");
    strcat(inbox_ask_rep_args, rep_hex);
    strcat(inbox_ask_rep_args, "\"}");
    CHECK(test, inbox_ask_bench_call(1, 1, 8, inbox_ask_rep_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_rep_text, sizeof inbox_ask_rep_text));
    CHECK_EQ_STR(test, inbox_ask_rep_text,
                 "A reply with unknown outcome cannot be made ready until a person resolves it.\n");
    strcpy(inbox_ask_rep_args, "{\"reply_id\":\"");
    strcat(inbox_ask_rep_args, rep_hex);
    strcat(inbox_ask_rep_args, "\",\"resolution\":\"not_sent\"}");
    CHECK(test, inbox_ask_bench_call(1, 1, 9, inbox_ask_rep_args));
    CHECK_EQ_U64(test, mail_replies_find(inbox_ask_bench_replies(&inbox_ask_rep_b), reply_id)->state, 5);
}

static void t_inbox_ask_inline_text_refused_without_echo(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    call_reply fixed;
    CHECK(test, inbox_ask_rep_seed(thread_id));
    inbox_ask_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    strcpy(inbox_ask_rep_args, "{\"thread_id\":\"");
    strcat(inbox_ask_rep_args, hex);
    strcat(inbox_ask_rep_args, "\",\"text\":\"secret-inline-draft\"}");
    CHECK(test, inbox_ask_bench_call(1, 1, 4, inbox_ask_rep_args));
    CHECK(test, inbox_ask_bench_last_reply(&fixed, inbox_ask_rep_text, sizeof inbox_ask_rep_text));
    CHECK_EQ_U64(test, fixed.is_error, 1);
    CHECK(test, strstr(inbox_ask_rep_text, "secret-inline-draft") == NULL);
}

CTEST_SUITE("inbox_ask_replies",
            {"inbox_ask_model_draft_disclosure_and_rewrite_flow",
             t_inbox_ask_model_draft_disclosure_and_rewrite_flow},
            {"inbox_ask_approve_refusals_and_ready_emit", t_inbox_ask_approve_refusals_and_ready_emit},
            {"inbox_ask_withdraw_and_resolve_unknown", t_inbox_ask_withdraw_and_resolve_unknown},
            {"inbox_ask_inline_text_refused_without_echo", t_inbox_ask_inline_text_refused_without_echo})
