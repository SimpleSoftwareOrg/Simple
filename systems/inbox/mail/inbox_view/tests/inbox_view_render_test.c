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

CTEST_SUITE("inbox_view_render",
            {"inbox_view_reply_reasons_all_17_pinned", t_inbox_view_reply_reasons_all_17_pinned},
            {"inbox_view_get_shows_ref_and_omits_removed_ref", t_inbox_view_get_shows_ref_and_omits_removed_ref},
            {"inbox_view_long_waiting_list_returns_blob_ref", t_inbox_view_long_waiting_list_returns_blob_ref})
