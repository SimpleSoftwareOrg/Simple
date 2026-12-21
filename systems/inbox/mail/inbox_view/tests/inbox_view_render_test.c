#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

static inbox_view_bench inbox_view_ren_b;
static char inbox_view_ren_blob[65536];
static char inbox_view_ren_text[2048];
static char inbox_view_ren_small[512];

static const char *const inbox_view_ren_reasons[17] = {
    "The replies table has 256 open replies and cannot accept another draft.\n",
    "The reply id does not exist in the replies state.\n",
    "The thread id has no recorded inbound message and recipient mark.\n",
    "The request carries an invalid field value or non-zero reserved bytes.\n",
    "The hash field is all zeroes or malformed.\n",
    "The channel number is outside 1 to 16.\n",
    "The author kind must be person or model.\n",
    "A person identifier greater than zero is required for this action.\n",
    "The reply cannot make that state transition from its current state.\n",
    "The approved hash or revision does not match the current draft.\n",
    "A person rewrite must change the text hash; disclosure stays set on model drafts.\n",
    "The channel answer window for this thread has already closed (closed at 1769943000 UTC).\n",
    "Another reply for this thread is already ready and in flight.\n",
    "A reply with unknown outcome cannot be made ready until a person resolves it.\n",
    "The answer window exceeds the allowed maximum of 31536000 seconds.\n",
    "A reply with this thread and nonce already exists.\n",
    "The far-side answer window for this record has already closed (closed at 1769943000 UTC).\n",
};

static bool inbox_view_ren_answer(uint8_t action, uint8_t outcome, uint8_t reason, int64_t detail_utc) {
    mail_inbox_answered ans;
    memset(&ans, 0, sizeof ans);
    ans.call = (call_request){.ticket = {.conn = 9, .person = 1, .tool = 0, .caller = 1},
                              .starts = 1, .address = {.system = 8, .slot = 1}};
    ans.action = action;
    ans.outcome = outcome;
    ans.reply_reason = reason;
    ans.detail_utc = detail_utc;
    return inbox_view_bench_step(&inbox_view_ren_b, MAIL_INBOX_ANSWERED, &ans, sizeof ans);
}

static bool inbox_view_ren_get(const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_inbox_answered ans;
    memset(&ans, 0, sizeof ans);
    ans.call = (call_request){.ticket = {.conn = 9, .person = 1, .tool = 1, .caller = 1},
                              .starts = 1, .address = {.system = 8, .slot = 1}};
    memcpy(ans.thread_id, thread_id, MAIL_ID_BYTES);
    ans.action = MAIL_INBOX_ACTION_GET;
    ans.outcome = MAIL_INBOX_OUTCOME_ALLOWED;
    return inbox_view_bench_step(&inbox_view_ren_b, MAIL_INBOX_ANSWERED, &ans, sizeof ans);
}

static void t_inbox_view_reply_reasons_all_17_pinned(ctest_t *test) {
    call_reply fixed;
    CHECK(test, inbox_view_bench_open(&inbox_view_ren_b));
    for (uint8_t reason = 1; reason <= 17; reason++) {
        int64_t detail = (reason == 12 || reason == 17) ? 1769943000 : 0;
        CHECK(test, inbox_view_ren_answer(8, MAIL_INBOX_OUTCOME_INVALID, reason, detail));
        CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed,
                                                inbox_view_ren_small, sizeof inbox_view_ren_small));
        CHECK_EQ_U64(test, fixed.is_error, 1);
        CHECK_EQ_STR(test, inbox_view_ren_small, inbox_view_ren_reasons[reason - 1U]);
    }
}

static bool inbox_view_ren_seed_mixed(uint8_t thread_id[MAIL_ID_BYTES]) {
    uint8_t thread_key[MAIL_HASH_BYTES];
    mail_receive_message second;
    clock_tick tick;
    if (!inbox_view_bench_open(&inbox_view_ren_b)) return false;
    if (!inbox_view_bench_seed_owner(&inbox_view_ren_b, "owner-fake@example.invalid")) return false;
    if (!inbox_view_bench_add_person(&inbox_view_ren_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    if (!inbox_view_bench_receive_msg(&inbox_view_ren_b, 3, 0x41, 44)) return false;
    inbox_view_ren_b.time_us += (int64_t)25 * 86400 * 1000000LL;
    memset(&second, 0, sizeof second);
    memset(second.ext_id_hash, 0x42, MAIL_HASH_BYTES);
    memset(second.thread_key_hash, 0x41, MAIL_HASH_BYTES);
    memset(second.text_hash, 0x2c, MAIL_HASH_BYTES);
    memset(second.sender_hash, 0xe4, MAIL_HASH_BYTES);
    second.text_bytes = 52;
    second.channel = 3;
    if (!inbox_view_bench_step(&inbox_view_ren_b, MAIL_RECEIVE_MESSAGE, &second, sizeof second)) return false;
    memset(thread_key, 0x41, sizeof thread_key);
    if (!mail_messages_derive_thread_id(3, thread_key, thread_id)) return false;
    inbox_view_ren_b.time_us += (int64_t)6 * 86400 * 1000000LL;
    tick = (clock_tick){.at_s = (uint32_t)(inbox_view_ren_b.time_us / 1000000LL),
                        .asked_s = (uint32_t)(inbox_view_ren_b.time_us / 1000000LL)};
    return inbox_view_bench_step(&inbox_view_ren_b, MAIL_CLOCK_TICK, &tick, sizeof tick);
}

static void t_inbox_view_get_shows_ref_and_omits_removed_ref(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    call_reply fixed;
    CHECK(test, inbox_view_ren_seed_mixed(thread_id));
    CHECK(test, inbox_view_ren_get(thread_id));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed,
                                            inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, strstr(inbox_view_ren_text, "fate=removed | blob=none\n") != NULL);
    CHECK(test, strstr(inbox_view_ren_text, "1b1b1b1b") == NULL);
    CHECK(test, strstr(inbox_view_ren_text, "fate=present | blob=2c2c2c2c") != NULL);
    CHECK(test, strstr(inbox_view_ren_text, ":52\n") != NULL);
}

static bool inbox_view_ren_seed_55(void) {
    if (!inbox_view_bench_open(&inbox_view_ren_b)) return false;
    if (!inbox_view_bench_seed_owner(&inbox_view_ren_b, "owner-fake@example.invalid")) return false;
    if (!inbox_view_bench_add_person(&inbox_view_ren_b, 1, "Owner", "owner-fake@example.invalid")) return false;
    for (uint8_t tag = 1; tag <= 55; tag++) {
        inbox_view_ren_b.time_us += 1000000;
        if (!inbox_view_bench_receive_msg(&inbox_view_ren_b, 1, tag, 10)) return false;
    }
    return true;
}

static void t_inbox_view_long_waiting_list_returns_blob_ref(ctest_t *test) {
    call_reply fixed;
    uint32_t blob_len = 0;
    uint8_t digest[SHA256_BYTES];
    CHECK(test, inbox_view_ren_seed_55());
    CHECK(test, inbox_view_ren_answer(MAIL_INBOX_ACTION_WAITING, MAIL_INBOX_OUTCOME_ALLOWED, 0, 0));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed,
                                            inbox_view_ren_small, sizeof inbox_view_ren_small));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK_EQ_U64(test, fixed.rows, 55);
    CHECK(test, strncmp(inbox_view_ren_small, "blob ", 5) == 0);
    CHECK(test, inbox_view_bench_count_kind(&inbox_view_ren_b, MAIL_IO_BLOB_PART) >= 1);
    CHECK_EQ_U64(test, inbox_view_bench_count_kind(&inbox_view_ren_b, MAIL_IO_BLOB_CLOSE), 1);
    CHECK(test, inbox_view_bench_reassemble_blob(&inbox_view_ren_b, inbox_view_ren_blob,
                                                 sizeof inbox_view_ren_blob, &blob_len));
    CHECK(test, sha256_of(inbox_view_ren_blob, blob_len, digest));
    CHECK(test, strstr(inbox_view_ren_small, " (55 of 55 rows)\n") != NULL);
}

static bool inbox_view_ren_fold(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload,
                          .time_us = inbox_view_ren_b.time_us, .stored = true};
    return evtest_kit_fold(&inbox_view_ren_b.kit, &event) == EVTEST_OK;
}

static bool inbox_view_ren_seed_reply(uint8_t channel, uint8_t tag, uint8_t reply_id[MAIL_ID_BYTES],
                                      uint8_t thread_id[MAIL_ID_BYTES]) {
    uint8_t thread_key[MAIL_HASH_BYTES];
    mail_reply_drafted drafted = {.created_utc = 1769940000, .text_bytes = 24, .person = 1,
                                  .channel = channel, .author_kind = 1};
    mail_reply_approved approved = {.approved_utc = 1769940005, .revision = 1, .person = 1};
    if (!inbox_view_bench_receive_msg(&inbox_view_ren_b, channel, tag, 24)) return false;
    memset(thread_key, tag, sizeof thread_key);
    if (!mail_messages_derive_thread_id(channel, thread_key, thread_id)) return false;
    memset(reply_id, (uint8_t)(tag + 0x10U), MAIL_ID_BYTES);
    memcpy(drafted.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(drafted.thread_id, thread_id, MAIL_ID_BYTES);
    memset(drafted.recipient_mark_hash, (int)((uint32_t)tag ^ 0xA5U), MAIL_HASH_BYTES);
    memset(drafted.text_hash, (int)((uint32_t)tag ^ 0x5AU), MAIL_HASH_BYTES);
    if (!inbox_view_ren_fold(MAIL_REPLY_DRAFTED, &drafted, sizeof drafted)) return false;
    memcpy(approved.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, drafted.text_hash, MAIL_HASH_BYTES);
    return inbox_view_ren_fold(MAIL_REPLY_APPROVED, &approved, sizeof approved);
}

static bool inbox_view_ren_mark_unknown(uint8_t tag, const uint8_t reply_id[MAIL_ID_BYTES],
                                        const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_reply_ready ready = {.ready_utc = 1769940006, .revision = 1, .text_bytes = 24, .approved_by = 1, .channel = 1};
    mail_reply_unknown unk = {.unknown_utc = 1769940007, .reason = 3};
    memcpy(ready.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(ready.thread_id, thread_id, MAIL_ID_BYTES);
    memset(ready.recipient_mark_hash, (int)((uint32_t)tag ^ 0xA5U), MAIL_HASH_BYTES);
    memset(ready.text_hash, (int)((uint32_t)tag ^ 0x5AU), MAIL_HASH_BYTES);
    if (!inbox_view_ren_fold(MAIL_REPLY_READY, &ready, sizeof ready)) return false;
    memcpy(unk.reply_id, reply_id, MAIL_ID_BYTES);
    return inbox_view_ren_fold(MAIL_REPLY_UNKNOWN, &unk, sizeof unk);
}

static bool inbox_view_ren_mark_window_closed(uint8_t tag, const uint8_t reply_id[MAIL_ID_BYTES],
                                              const uint8_t thread_id[MAIL_ID_BYTES]) {
    mail_reply_ready ready = {.ready_utc = 1769940006, .revision = 1, .text_bytes = 24, .approved_by = 1, .channel = 3};
    mail_reply_failed failed = {.failed_utc = 1769940008, .reason = MAIL_REPLY_FAIL_WINDOW_CLOSED};
    memcpy(ready.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(ready.thread_id, thread_id, MAIL_ID_BYTES);
    memset(ready.recipient_mark_hash, (int)((uint32_t)tag ^ 0xA5U), MAIL_HASH_BYTES);
    memset(ready.text_hash, (int)((uint32_t)tag ^ 0x5AU), MAIL_HASH_BYTES);
    memcpy(failed.reply_id, reply_id, MAIL_ID_BYTES);
    if (!inbox_view_ren_fold(MAIL_REPLY_READY, &ready, sizeof ready)) return false;
    return inbox_view_ren_fold(MAIL_REPLY_FAILED_WINDOW_CLOSED, &failed, sizeof failed);
}

static bool inbox_view_ren_open_owner(void) {
    if (!inbox_view_bench_open(&inbox_view_ren_b)) return false;
    if (!inbox_view_bench_seed_owner(&inbox_view_ren_b, "owner-fake@example.invalid")) return false;
    return inbox_view_bench_add_person(&inbox_view_ren_b, 1, "Owner", "owner-fake@example.invalid");
}

static void t_inbox_view_window_closed_shows_in_waiting(ctest_t *test) {
    uint8_t page_reply[MAIL_ID_BYTES];
    uint8_t page_thread[MAIL_ID_BYTES];
    call_reply fixed;
    CHECK(test, inbox_view_ren_open_owner() && inbox_view_ren_seed_reply(3, 0x53U, page_reply, page_thread));
    CHECK(test, inbox_view_ren_mark_window_closed(0x53U, page_reply, page_thread));
    CHECK(test, inbox_view_ren_answer(MAIL_INBOX_ACTION_WAITING, MAIL_INBOX_OUTCOME_ALLOWED, 0, 0));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK(test, strstr(inbox_view_ren_text, " | status=window closed\n") != NULL);
}

static void t_inbox_view_unknown_shows_resolve_action(ctest_t *test) {
    uint8_t tg_reply[MAIL_ID_BYTES];
    uint8_t tg_thread[MAIL_ID_BYTES];
    call_reply fixed;
    CHECK(test, inbox_view_ren_open_owner() && inbox_view_ren_seed_reply(1, 0x51U, tg_reply, tg_thread));
    CHECK(test, inbox_view_ren_mark_unknown(0x51U, tg_reply, tg_thread));
    CHECK(test, inbox_view_ren_answer(MAIL_INBOX_ACTION_WAITING, MAIL_INBOX_OUTCOME_ALLOWED, 0, 0));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK(test, strstr(inbox_view_ren_text, " | action=inbox_reply_resolve\n") != NULL);
    CHECK(test, inbox_view_ren_get(tg_thread));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK(test, strstr(inbox_view_ren_text, " | action=inbox_reply_resolve | fate=") != NULL);
}

static void t_inbox_view_unsupported_approve_and_waiting(ctest_t *test) {
    uint8_t page_reply[MAIL_ID_BYTES];
    uint8_t page_thread[MAIL_ID_BYTES];
    mail_inbox_answered ans = {.action = MAIL_INBOX_ACTION_REPLY_APPROVE, .outcome = MAIL_INBOX_OUTCOME_ALLOWED};
    call_reply fixed;
    CHECK(test, inbox_view_ren_open_owner() && inbox_view_ren_seed_reply(5, 0x52U, page_reply, page_thread));
    CHECK(test, inbox_view_ren_answer(MAIL_INBOX_ACTION_WAITING, MAIL_INBOX_OUTCOME_ALLOWED, 0, 0));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK(test, strstr(inbox_view_ren_text, " | status=not supported\n") != NULL);
    memcpy(ans.reply_id, page_reply, MAIL_ID_BYTES);
    ans.call = (call_request){.ticket = {.conn = 9, .person = 1, .caller = 1}, .starts = 1, .address = {.system = 8, .slot = 1}};
    CHECK(test, inbox_view_bench_step(&inbox_view_ren_b, MAIL_INBOX_ANSWERED, &ans, sizeof ans));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_small, sizeof inbox_view_ren_small));
    CHECK(test, strstr(inbox_view_ren_small, "not supported: outbound replies are not supported on this channel.\n") != NULL);
}

static void inbox_view_ren_check_wait_and_get(ctest_t *test, const uint8_t thread_id[MAIL_ID_BYTES],
                                              const char *want_wait, const char *want_get) {
    call_reply fixed;
    CHECK(test, inbox_view_ren_answer(MAIL_INBOX_ACTION_WAITING, MAIL_INBOX_OUTCOME_ALLOWED, 0, 0));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK(test, strstr(inbox_view_ren_text, want_wait) != NULL);
    CHECK(test, strstr(inbox_view_ren_text, "person_id=") == NULL);
    CHECK(test, inbox_view_ren_get(thread_id));
    CHECK(test, inbox_view_bench_last_reply(&inbox_view_ren_b, &fixed, inbox_view_ren_text, sizeof inbox_view_ren_text));
    CHECK(test, strstr(inbox_view_ren_text, want_get) != NULL);
}

static void t_inbox_view_get_and_waiting_show_person_link(ctest_t *test) {
    uint8_t thread_key[MAIL_HASH_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_thread_linked linked = {.linked_utc = 1769940000, .person_id = 42, .linked_by = 1};
    CHECK(test, inbox_view_ren_open_owner() && inbox_view_bench_receive_msg(&inbox_view_ren_b, 1, 0x61U, 24));
    memset(thread_key, 0x61U, sizeof thread_key);
    CHECK(test, mail_messages_derive_thread_id(1, thread_key, thread_id));
    inbox_view_ren_check_wait_and_get(test, thread_id, " | linked=no\n", " | person_id=0 | ");
    memcpy(linked.thread_id, thread_id, MAIL_ID_BYTES);
    CHECK(test, inbox_view_ren_fold(MAIL_THREAD_LINKED, &linked, sizeof linked));
    inbox_view_ren_check_wait_and_get(test, thread_id, " | linked=yes\n", " | person_id=42 | ");
}

CTEST_SUITE("inbox_view_render",
            {"inbox_view_reply_reasons_all_17_pinned", t_inbox_view_reply_reasons_all_17_pinned},
            {"inbox_view_get_shows_ref_and_omits_removed_ref", t_inbox_view_get_shows_ref_and_omits_removed_ref},
            {"inbox_view_long_waiting_list_returns_blob_ref", t_inbox_view_long_waiting_list_returns_blob_ref},
            {"inbox_view_window_closed_shows_in_waiting", t_inbox_view_window_closed_shows_in_waiting},
            {"inbox_view_unknown_shows_resolve_action", t_inbox_view_unknown_shows_resolve_action},
            {"inbox_view_unsupported_approve_and_waiting", t_inbox_view_unsupported_approve_and_waiting},
            {"inbox_view_get_and_waiting_show_person_link", t_inbox_view_get_and_waiting_show_person_link})
