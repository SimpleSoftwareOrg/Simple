#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

static void t_echo_and_own_sender_are_dropped_and_counted(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_1\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"guest_1\"},\"recipient\":{\"id\":\"page_acct_1\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"m_echo\",\"text\":\"x\",\"is_echo\":true}},"
        "{\"sender\":{\"id\":\"page_acct_1\"},\"recipient\":{\"id\":\"guest_1\"},"
        "\"timestamp\":1700000101000,\"message\":{\"mid\":\"m_own\",\"text\":\"y\"}}],"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"c_own\",\"post_id\":\"p1\","
        "\"from\":{\"id\":\"page_acct_1\"},\"message\":\"z\"}}]}]}";
    sources_hook_ended ended;
    hooks_in_counters counters;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_1"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.echo, 1);
    CHECK_EQ_U64(test, ended.own_sender, 2);
    counters = hooks_in_counters_of(hooks_in_bench_book());
    CHECK_EQ_U64(test, counters.echo, 1);
    CHECK_EQ_U64(test, counters.own_sender, 2);
}

static void t_wrong_account_drops_entry_even_when_id_follows_array(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"page\",\"entry\":[{\"messaging\":[{\"sender\":{\"id\":\"guest_1\"},"
        "\"recipient\":{\"id\":\"other_acct\"},\"timestamp\":1700000100000,"
        "\"message\":{\"mid\":\"m_other\",\"text\":\"no\"}}],\"id\":\"other_acct\",\"time\":1700000100},"
        "{\"id\":\"page_acct_1\",\"time\":1700000100,\"messaging\":[{\"sender\":{\"id\":\"guest_2\"},"
        "\"recipient\":{\"id\":\"page_acct_1\"},\"timestamp\":1700000101000,"
        "\"message\":{\"mid\":\"m_ok\",\"text\":\"yes\"}}]}]}";
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_1"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.wrong_account, 1);
    CHECK_EQ_U64(test, ended.accepted, 1);
}

static hooks_in_book hooks_in_rules_snapshot;

static void t_repeat_and_restart_produce_nothing_twice(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"instagram\",\"entry\":[{\"id\":\"ig_1\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"g1\"},\"recipient\":{\"id\":\"ig_1\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"dup_mid\",\"text\":\"hello\"}},"
        "{\"sender\":{\"id\":\"g1\"},\"recipient\":{\"id\":\"ig_1\"},"
        "\"timestamp\":1700000100000,\"message\":{\"mid\":\"dup_mid\",\"text\":\"hello\"}}]}]}";
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(2, "ig_1"));
    CHECK(test, hooks_in_bench_deliver_json(2, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.duplicate, 1);
    memcpy(&hooks_in_rules_snapshot, hooks_in_bench_book(), sizeof hooks_in_rules_snapshot);
    CHECK(test, hooks_in_bench_refold());
    CHECK(test, memcmp(&hooks_in_rules_snapshot, hooks_in_bench_book(), sizeof hooks_in_rules_snapshot) == 0);
    CHECK(test, hooks_in_bench_deliver_json(2, 1700000300, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.duplicate, 2);
}

static void t_edited_comment_is_new_record_in_same_thread(ctest_t *test) {
    static const char add_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p_1\",\"time\":1700000100,"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"c_1\",\"post_id\":\"post_9\","
        "\"from\":{\"id\":\"g1\"},\"message\":\"first\",\"verb\":\"add\"}}]}]}";
    static const char edit_body[] =
        "{\"object\":\"page\",\"entry\":[{\"changes\":[{\"field\":\"feed\",\"value\":{"
        "\"comment_id\":\"c_1\",\"post_id\":\"post_9\",\"from\":{\"id\":\"g1\"},"
        "\"message\":\"second\",\"verb\":\"edited\"}}],\"id\":\"p_1\",\"time\":1700000200}]}";
    sources_message_ready first;
    sources_message_ready second;
    sources_hook_seen seen;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "p_1"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000150, add_body, NULL));
    CHECK(test, hooks_in_bench_read_ready(0, &first));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000250, edit_body, NULL));
    CHECK(test, hooks_in_bench_read_ready(0, &second));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK_EQ_MEM(test, first.thread_key_hash, 32, second.thread_key_hash, 32);
    CHECK(test, memcmp(first.ext_id_hash, second.ext_id_hash, 32) != 0);
    CHECK_EQ_U64(test, seen.edited, 1);
    CHECK_EQ_I64(test, seen.item_utc, 1700000200);
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000300, edit_body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
}

static void t_removed_comment_is_counted_and_not_emitted(ctest_t *test) {
    static const char body[] =
        "{\"object\":\"instagram\",\"entry\":[{\"id\":\"ig_1\",\"time\":1700000100,"
        "\"changes\":[{\"field\":\"comments\",\"value\":{\"id\":\"c_del_1\",\"verb\":\"remove\"}},"
        "{\"field\":\"comments\",\"value\":{\"id\":\"c_del_2\",\"from\":{\"id\":\"g1\"},\"verb\":\"remove\"}}]}]}";
    sources_hook_ended ended;
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(2, "ig_1"));
    CHECK(test, hooks_in_bench_deliver_json(2, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, hooks_in_bench_read_ended(0, &ended));
    CHECK_EQ_U64(test, ended.removed, 2);
}

static void t_window_settings_and_saturation_at_edge(ctest_t *test) {
    static const char dm_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p_1\",\"time\":1700000100,"
        "\"messaging\":[{\"sender\":{\"id\":\"g1\"},\"recipient\":{\"id\":\"p_1\"},"
        "\"timestamp\":9223372036854000000,\"message\":{\"mid\":\"m_sat\",\"text\":\"hi\"}}]}]}";
    static const char cmt_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"p_1\",\"time\":1000,"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"c_win\",\"post_id\":\"po_1\","
        "\"from\":{\"id\":\"g1\"},\"message\":\"yo\"}}]}]}";
    hooks_in_bench_account pair = {.product = 1, .account_id = "p_1"};
    sources_hook_seen seen;
    CHECK(test, hooks_in_bench_open());
    CHECK_EQ_U64(test, hooks_in_dm_window_s(hooks_in_bench_book()), 86400);
    CHECK_EQ_U64(test, hooks_in_comment_window_s(hooks_in_bench_book()), 604800);
    CHECK(test, hooks_in_bench_set_settings(3600, 7200, &pair, 1));
    CHECK(test, hooks_in_bench_set_settings(0, 0, &pair, 1));
    CHECK_EQ_U64(test, hooks_in_dm_window_s(hooks_in_bench_book()), 3600);
    CHECK_EQ_U64(test, hooks_in_comment_window_s(hooks_in_bench_book()), 7200);
    CHECK(test, hooks_in_bench_deliver_json(1, 1000, cmt_body, NULL));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK_EQ_I64(test, seen.window_closes_utc, 8200);
    CHECK(test, hooks_in_bench_deliver_json(1, 1000, dm_body, NULL));
    CHECK(test, hooks_in_bench_read_seen(0, &seen));
    CHECK_EQ_I64(test, seen.item_utc, 9223372036854000LL);
    CHECK_EQ_I64(test, seen.window_closes_utc, 9223372036857600LL);
}

CTEST_SUITE("hooks_in_rules",
            {"echo_and_own_sender_are_dropped_and_counted", t_echo_and_own_sender_are_dropped_and_counted},
            {"wrong_account_drops_entry_even_when_id_follows_array",
             t_wrong_account_drops_entry_even_when_id_follows_array},
            {"repeat_and_restart_produce_nothing_twice", t_repeat_and_restart_produce_nothing_twice},
            {"edited_comment_is_new_record_in_same_thread", t_edited_comment_is_new_record_in_same_thread},
            {"removed_comment_is_counted_and_not_emitted", t_removed_comment_is_counted_and_not_emitted},
            {"window_settings_and_saturation_at_edge", t_window_settings_and_saturation_at_edge})
