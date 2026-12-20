#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_setup/tests/inbox_setup_bench.h"

static inbox_setup_bench setup_act_bench;
static char setup_act_reply[512];
static char setup_act_args[256];

static bool inbox_setup_act_call(uint16_t tool, const char *args) {
    inbox_setup_call_spec spec = {.caller = 1, .person = 1, .tool = tool, .args_json = args};
    return inbox_setup_bench_call(&setup_act_bench, &spec);
}

static bool inbox_setup_act_recv(uint8_t msg_tag, uint8_t thread_tag, uint8_t *out_thread) {
    inbox_setup_msg_spec spec = {.channel = 1, .msg_tag = msg_tag, .thread_tag = thread_tag,
                                 .out_thread = out_thread};
    return inbox_setup_bench_receive(&setup_act_bench, &spec);
}

static bool inbox_setup_act_seed(void) {
    if (!inbox_setup_bench_open(&setup_act_bench)) return false;
    if (!inbox_setup_bench_seed_owner(&setup_act_bench, "owner-fake@example.invalid")) return false;
    return inbox_setup_bench_add_person(&setup_act_bench, 1, "Owner One", "owner-fake@example.invalid");
}

static void inbox_setup_act_expect_str(ctest_t *test, uint16_t tool, const char *args, const char *want) {
    call_reply fixed;
    CHECK(test, inbox_setup_act_call(tool, args));
    CHECK(test, inbox_setup_bench_last_reply(&fixed, setup_act_reply, sizeof setup_act_reply));
    CHECK_EQ_STR(test, setup_act_reply, want);
}

static void t_settings_returns_defaults_without_personal_data(ctest_t *test) {
    CHECK(test, inbox_setup_act_seed());
    inbox_setup_act_expect_str(test, 11, "{}",
        "{\"channel\":1,\"open_days\":30,\"closed_days\":7,\"answer_window_s\":0,\"grants\":0,\"erased\":0}\n");
    CHECK(test, strstr(setup_act_reply, "owner-fake") == NULL);
    CHECK(test, strstr(setup_act_reply, "Owner One") == NULL);
}

static void t_window_and_retention_enforce_note_bounds(ctest_t *test) {
    CHECK(test, inbox_setup_act_seed());
    inbox_setup_act_expect_str(test, 14, "{\"channel\":1,\"window_s\":31536001}",
                               "Refused: window_s must be between 0 and 31536000 seconds.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_window_count(), 0);
    inbox_setup_act_expect_str(test, 14, "{\"channel\":1,\"window_s\":3600}", "Updated answer window.\n");
    CHECK_EQ_U64(test, mail_replies_window_s(inbox_setup_bench_replies(), 1), 3600);
    inbox_setup_act_expect_str(test, 15, "{\"channel\":1,\"open_days\":31,\"closed_days\":7}",
                               "Refused: open_days must be between 1 and 30 days.\n");
    inbox_setup_act_expect_str(test, 15, "{\"channel\":1,\"open_days\":30,\"closed_days\":8}",
                               "Refused: closed_days must be between 1 and 7 days.\n");
    inbox_setup_act_expect_str(test, 15, "{\"channel\":1,\"open_days\":14,\"closed_days\":3}",
                               "Updated retention setting.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_retention_count(), 1);
}

static void t_erase_thread_requires_confirm_and_sweeps_blobs(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    uint8_t hash_one[MAIL_HASH_BYTES];
    uint8_t hash_two[MAIL_HASH_BYTES];
    char hex[33];
    memset(hash_one, 0x11 ^ 0x5AU, MAIL_HASH_BYTES);
    memset(hash_two, 0x12 ^ 0x5AU, MAIL_HASH_BYTES);
    CHECK(test, inbox_setup_act_seed());
    CHECK(test, inbox_setup_act_recv(0x11, 0x21, thread_id));
    CHECK(test, inbox_setup_act_recv(0x12, 0x21, thread_id));
    inbox_setup_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(setup_act_args, sizeof setup_act_args, "{\"thread_id\":\"%s\",\"confirm\":\"wrong\"}", hex);
    inbox_setup_act_expect_str(test, 16, setup_act_args,
                               "Refused: confirm must match 'erase thread <thread_id>'.\n");
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    snprintf(setup_act_args, sizeof setup_act_args, "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", hex, hex);
    inbox_setup_act_expect_str(test, 16, setup_act_args, "{\"erased\":true,\"swept\":2,\"remaining\":0}\n");
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 1);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 2);
    CHECK_EQ_U64(test, mail_messages_blob_fate(inbox_setup_bench_messages(), hash_one), 2);
    CHECK_EQ_U64(test, mail_messages_blob_fate(inbox_setup_bench_messages(), hash_two), 2);
    CHECK(test, inbox_view_thread_erased(inbox_setup_bench_access(), thread_id));
    inbox_setup_act_expect_str(test, 16, setup_act_args, "Not found: no such thread.\n");
}

static void t_erase_thread_batches_over_64_messages(ctest_t *test) {
    uint8_t thread_id[MAIL_ID_BYTES];
    char hex[33];
    CHECK(test, inbox_setup_act_seed());
    for (uint8_t idx = 1; idx <= 66; idx++) {
        CHECK(test, inbox_setup_act_recv(idx, 0x33, thread_id));
    }
    inbox_setup_bench_hex(thread_id, MAIL_ID_BYTES, hex);
    snprintf(setup_act_args, sizeof setup_act_args, "{\"thread_id\":\"%s\",\"confirm\":\"erase thread %s\"}", hex, hex);
    inbox_setup_act_expect_str(test, 16, setup_act_args, "{\"erased\":true,\"swept\":64,\"remaining\":2}\n");
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 64);
    inbox_setup_act_expect_str(test, 16, setup_act_args, "{\"erased\":true,\"swept\":2,\"remaining\":0}\n");
    CHECK_EQ_U64(test, inbox_setup_bench_erased_count(), 0);
    CHECK_EQ_U64(test, inbox_setup_bench_removed_count(), 2);
}

static void t_sizes_and_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(inbox_setup_audit_row), 56);
    CHECK_EQ_U64(test, sizeof(inbox_setup_audit_book), 229416);
    CHECK_EQ_U64(test, sizeof(inbox_setup_state), 229416);
    CHECK_EQ_U64(test, sizeof(inbox_setup_scratch), 266240);
    CHECK_EQ_U64(test, INBOX_SETUP_ERASE_BATCH, 64);
    CHECK_EQ_U64(test, MAIL_SETUP_OPEN_MAX_DAYS, 30);
    CHECK_EQ_U64(test, MAIL_SETUP_CLOSED_MAX_DAYS, 7);
    CHECK_EQ_U64(test, MAIL_SETUP_GRANT_MAX_S, 31536000);
}

CTEST_SUITE("inbox_setup_actions",
            {"settings_returns_defaults_without_personal_data", t_settings_returns_defaults_without_personal_data},
            {"window_and_retention_enforce_note_bounds", t_window_and_retention_enforce_note_bounds},
            {"erase_thread_requires_confirm_and_sweeps_blobs", t_erase_thread_requires_confirm_and_sweeps_blobs},
            {"erase_thread_batches_over_64_messages", t_erase_thread_batches_over_64_messages},
            {"sizes_and_limits_pinned", t_sizes_and_limits_pinned})
