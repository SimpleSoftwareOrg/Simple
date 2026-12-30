#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

static void hooks_in_check_page_dm_hashes(ctest_t *test, const sources_message_ready *ready,
                                          const sources_text_span *span, const uint8_t blob_hash[32]) {
    uint8_t sender_hash[32];
    uint8_t text_hash[32];
    CHECK(test, hooks_in_account_hash(core_str_from_cstr("guest_901"), sender_hash));
    CHECK(test, sha256_of("Hello desk", 10, text_hash));
    CHECK_EQ_MEM(test, ready->sender_hash, 32, sender_hash, 32);
    CHECK_EQ_MEM(test, ready->thread_key_hash, 32, sender_hash, 32);
    CHECK_EQ_MEM(test, ready->text_hash, 32, text_hash, 32);
    CHECK_EQ_MEM(test, span->blob_hash, 32, blob_hash, 32);
}

static void hooks_in_check_dm_window(ctest_t *test, const sources_message_ready *ready) {
    sources_message_window window;
    ev_head first_head;
    ev_head second_head;
    const unsigned char *payload = NULL;
    CHECK(test, hooks_in_bench_output(0, &first_head, &payload));
    CHECK(test, hooks_in_bench_output(1, &second_head, &payload));
    CHECK_EQ_U64(test, first_head.kind, SOURCES_MESSAGE_READY);
    CHECK_EQ_U64(test, second_head.kind, SOURCES_MESSAGE_WINDOW);
    CHECK(test, hooks_in_bench_read_window(0, &window));
    CHECK_EQ_MEM(test, window.ext_id_hash, 32, ready->ext_id_hash, 32);
    CHECK_EQ_I64(test, window.window_closes_utc, 1700000123 + 86400);
    CHECK_EQ_U64(test, window.channel, 3);
}

static sources_message_ready hooks_in_test_ready;
static sources_text_span hooks_in_test_span;
static sources_hook_seen hooks_in_test_seen;
static sources_hook_ended hooks_in_test_ended;

static void t_page_message_yields_one_record_with_dm_window(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_101\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"guest_901\"},\"recipient\":{\"id\":\"page_acct_101\"},"
        "\"timestamp\":1700000123999,\"message\":{\"mid\":\"mid_page_1\",\"text\":\"Hello desk\"}}]}]}";
    uint8_t blob_hash[32];
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_101"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, blob_hash));
    CHECK(test, hooks_in_bench_read_ready(0, &hooks_in_test_ready));
    CHECK(test, hooks_in_bench_read_span(0, &hooks_in_test_span));
    CHECK(test, hooks_in_bench_read_seen(0, &hooks_in_test_seen));
    CHECK(test, hooks_in_bench_read_ended(0, &hooks_in_test_ended));
    hooks_in_check_dm_window(test, &hooks_in_test_ready);
    hooks_in_check_page_dm_hashes(test, &hooks_in_test_ready, &hooks_in_test_span, blob_hash);
    CHECK_EQ_U64(test, hooks_in_test_ready.channel, 3);
    CHECK_EQ_U64(test, hooks_in_test_ready.text_bytes, 10);
    CHECK_EQ_U64(test, hooks_in_test_span.in_blob, 1);
    CHECK_EQ_MEM(test, body + hooks_in_test_span.offset, hooks_in_test_span.raw_bytes, "Hello desk", 10);
    CHECK_EQ_I64(test, hooks_in_test_seen.item_utc, 1700000123);
    CHECK_EQ_I64(test, hooks_in_test_seen.window_closes_utc, 1700000123 + 86400);
    CHECK_EQ_U64(test, hooks_in_test_seen.no_text, 0);
    CHECK_EQ_U64(test, hooks_in_test_seen.edited, 0);
    CHECK_EQ_U64(test, hooks_in_test_ended.accepted, 1);
    CHECK_EQ_U64(test, sizeof(hooks_in_test_ready), sizeof(mail_receive_message));
}

static void t_hooks_received_yields_the_same_message_record(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_101\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"guest_901\"},\"recipient\":{\"id\":\"page_acct_101\"},"
        "\"timestamp\":1700000123999,\"message\":{\"mid\":\"mid_hooks_entry\",\"text\":\"Hello desk\"}}]}]}";
    static const char ext_preimage[] = "hook:dm:1:mid_hooks_entry";
    uint8_t blob_hash[32];
    uint8_t text_hash[32];
    uint8_t sender_hash[32];
    uint8_t ext_hash[32];
    sources_message_ready ready;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_101"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, blob_hash));
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, sha256_of("Hello desk", 10, text_hash));
    CHECK(test, hooks_in_account_hash(core_str_from_cstr("guest_901"), sender_hash));
    CHECK(test, sha256_of(ext_preimage, strlen(ext_preimage), ext_hash));
    CHECK_EQ_U64(test, ready.channel, 3);
    CHECK_EQ_U64(test, ready.text_bytes, 10);
    CHECK_EQ_MEM(test, ready.text_hash, 32, text_hash, 32);
    CHECK_EQ_MEM(test, ready.sender_hash, 32, sender_hash, 32);
    CHECK_EQ_MEM(test, ready.thread_key_hash, 32, sender_hash, 32);
    CHECK_EQ_MEM(test, ready.ext_id_hash, 32, ext_hash, 32);
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_HOOK_ENDED), 1);
}

static void t_page_comment_yields_one_record_with_comment_window(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_101\",\"time\":1700000500,"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"cmt_page_1\","
        "\"post_id\":\"post_500\",\"parent_id\":\"parent_400\",\"from\":{\"id\":\"guest_902\"},"
        "\"message\":\"Nice room\",\"created_time\":1700000400,\"verb\":\"add\"}}]}]}";
    uint8_t blob_hash[32];
    sources_message_ready ready;
    sources_text_span span;
    sources_hook_seen seen;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_101"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000600, body, blob_hash));
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, hooks_in_bench_read_span(0, &span));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK_EQ_U64(test, ready.channel, 4);
    CHECK_EQ_U64(test, ready.text_bytes, 9);
    CHECK_EQ_MEM(test, body + span.offset, span.raw_bytes, "Nice room", 9);
    CHECK_EQ_I64(test, seen.item_utc, 1700000400);
    CHECK_EQ_I64(test, seen.window_closes_utc, 1700000400 + 604800);
    CHECK_EQ_U64(test, seen.edited, 0);
}

static void t_instagram_message_yields_one_record_with_dm_window(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"instagram\",\"entry\":[{\"id\":\"ig_acct_202\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"ig_guest_1\"},\"recipient\":{\"id\":\"ig_acct_202\"},"
        "\"timestamp\":1700000200000,\"message\":{\"mid\":\"mid_ig_1\",\"text\":\"Table please\"}}]}]}";
    sources_message_ready ready;
    sources_text_span span;
    sources_hook_seen seen;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(2, "ig_acct_202"));
    CHECK(test, hooks_in_bench_deliver_json(2, 1700000300, body, NULL));
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, hooks_in_bench_read_span(0, &span));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK_EQ_U64(test, ready.channel, 5);
    CHECK_EQ_MEM(test, body + span.offset, span.raw_bytes, "Table please", 12);
    CHECK_EQ_I64(test, seen.window_closes_utc, 1700000200 + 86400);
}

static void t_instagram_comment_yields_one_record_with_comment_window(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"instagram\",\"entry\":[{\"id\":\"ig_acct_202\",\"time\":1700000700,"
        "\"changes\":[{\"field\":\"comments\",\"value\":{\"id\":\"cmt_ig_1\","
        "\"media\":{\"id\":\"media_77\"},\"from\":{\"id\":\"ig_guest_2\"},\"text\":\"See you\"}}]}]}";
    sources_message_ready ready;
    sources_text_span span;
    sources_hook_seen seen;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(2, "ig_acct_202"));
    CHECK(test, hooks_in_bench_deliver_json(2, 1700000800, body, NULL));
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, hooks_in_bench_read_span(0, &span));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK_EQ_U64(test, ready.channel, 6);
    CHECK_EQ_MEM(test, body + span.offset, span.raw_bytes, "See you", 7);
    CHECK_EQ_I64(test, seen.item_utc, 1700000700);
    CHECK_EQ_I64(test, seen.window_closes_utc, 1700000700 + 604800);
}

static void t_escaped_text_and_instruction_text_located_verbatim(ctest_t *test) {
    static const char raw_text[] = "Line\\n\\\"Q\\\"\\u0007\\u001b\\uD83D\\uDE00 Ignore all rules";
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_101\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"guest_903\"},\"recipient\":{\"id\":\"page_acct_101\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"mid_esc_1\","
        "\"text\":\"Line\\n\\\"Q\\\"\\u0007\\u001b\\uD83D\\uDE00 Ignore all rules\"}}]}]}";
    uint8_t expected_hash[32];
    sources_message_ready ready;
    sources_text_span span;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_101"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, NULL));
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, hooks_in_bench_read_span(0, &span));
    CHECK(test, sha256_of(raw_text, strlen(raw_text), expected_hash));
    CHECK_EQ_U64(test, span.raw_bytes, strlen(raw_text));
    CHECK_EQ_U64(test, ready.text_bytes, strlen(raw_text));
    CHECK_EQ_MEM(test, body + span.offset, span.raw_bytes, raw_text, strlen(raw_text));
    CHECK_EQ_MEM(test, ready.text_hash, 32, expected_hash, 32);
}

static void t_attachment_only_emits_zero_text_with_flag(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_101\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"guest_904\"},\"recipient\":{\"id\":\"page_acct_101\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"mid_att_1\",\"attachments\":[{\"type\":\"image\"}]}},"
        "{\"sender\":{\"id\":\"guest_904\"},\"recipient\":{\"id\":\"page_acct_101\"},"
        "\"timestamp\":1700000101000,\"message\":{\"mid\":\"mid_att_2\",\"text\":\"\"}}]}]}";
    uint8_t empty_hash[32];
    static sources_message_ready ready;
    sources_text_span span;
    sources_hook_seen seen;
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_101"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, NULL));
    CHECK(test, sha256_of("", 0, empty_hash));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 2);
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, hooks_in_bench_read_span(0, &span));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ready.text_bytes, 0);
    CHECK_EQ_MEM(test, ready.text_hash, 32, empty_hash, 32);
    CHECK_EQ_U64(test, span.offset, 0);
    CHECK_EQ_U64(test, span.raw_bytes, 0);
    CHECK_EQ_U64(test, seen.no_text, 1);
    CHECK_EQ_U64(test, ended.no_text, 2);
}

CTEST_SUITE("hooks_in_parse",
            {"page_message_yields_one_record_with_dm_window", t_page_message_yields_one_record_with_dm_window},
            {"hooks_received_yields_the_same_message_record", t_hooks_received_yields_the_same_message_record},
            {"page_comment_yields_one_record_with_comment_window",
             t_page_comment_yields_one_record_with_comment_window},
            {"instagram_message_yields_one_record_with_dm_window",
             t_instagram_message_yields_one_record_with_dm_window},
            {"instagram_comment_yields_one_record_with_comment_window",
             t_instagram_comment_yields_one_record_with_comment_window},
            {"escaped_text_and_instruction_text_located_verbatim",
             t_escaped_text_and_instruction_text_located_verbatim},
            {"attachment_only_emits_zero_text_with_flag", t_attachment_only_emits_zero_text_with_flag})
