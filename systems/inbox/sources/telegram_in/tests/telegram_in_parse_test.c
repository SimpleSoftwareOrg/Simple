#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static void t_chat_off_allow_list_dropped_and_counted(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":10,\"message\":{\"message_id\":1,\"date\":1700000010,"
        "\"chat\":{\"id\":9999,\"type\":\"private\"},\"from\":{\"id\":9999},\"text\":\"hidden note\"}}]}";
    telegram_in_counts counts;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(1001) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_TEXT_SPAN), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 1);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 11);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, counts.updates, 1);
    CHECK_EQ_U64(test, counts.accepted, 0);
    CHECK_EQ_U64(test, counts.dropped, 1);
    CHECK(test, telegram_in_bench_all_outputs_lack("hidden note"));
}

static void t_direct_message_accepted_with_text_span(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":5,\"message\":{\"message_id\":9,\"date\":1700000050,"
        "\"chat\":{\"id\":2002,\"type\":\"private\"},\"from\":{\"id\":2002},\"text\":\"fake dm body\"}}]}";
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    ev_head head;
    const unsigned char *payload = NULL;
    sources_message_ready ready;
    sources_text_span span;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(2002) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_blob(200, body, blob_hash));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_TEXT_SPAN), 1);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&ready, payload, sizeof ready);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_TEXT_SPAN, 0, &head, &payload));
    memcpy(&span, payload, sizeof span);
    CHECK(test, sha256_of("fake dm body", 12, text_hash));
    CHECK_EQ_U64(test, ready.channel, 1);
    CHECK_EQ_U64(test, ready.text_bytes, 12);
    CHECK_EQ_MEM(test, ready.text_hash, 32, text_hash, 32);
    CHECK_EQ_U64(test, span.in_blob, 1);
    CHECK_EQ_MEM(test, span.blob_hash, 32, blob_hash, 32);
    CHECK_EQ_I64(test, span.received_utc, 1700000050);
    CHECK_EQ_U64(test, span.raw_bytes, 14);
    CHECK_EQ_MEM(test, body + span.offset, span.raw_bytes, "\"fake dm body\"", 14);
}

static void t_direct_message_emits_recipient_blob_ref(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":5,\"message\":{\"message_id\":9,\"date\":1700000050,"
        "\"chat\":{\"id\":2002,\"type\":\"private\"},\"from\":{\"id\":2002},\"text\":\"fake dm body\"}}]}";
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    uint8_t expect_chat_hash[SOURCES_HASH_BYTES];
    uint32_t expect_chat_bytes = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    sources_message_ready ready;
    sources_recipient_blob recipient;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(2002) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_blob(200, body, blob_hash));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_RECIPIENT_BLOB), 1);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&ready, payload, sizeof ready);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_RECIPIENT_BLOB, 0, &head, &payload));
    memcpy(&recipient, payload, sizeof recipient);
    CHECK(test, telegram_in_chat_blob_hash(2002, expect_chat_hash, &expect_chat_bytes));
    CHECK_EQ_U64(test, expect_chat_bytes, 4);
    CHECK_EQ_U64(test, recipient.blob_bytes, 4);
    CHECK_EQ_U64(test, recipient.channel, 1);
    CHECK_EQ_MEM(test, recipient.blob_hash, 32, expect_chat_hash, 32);
    CHECK_EQ_MEM(test, recipient.thread_key_hash, 32, ready.thread_key_hash, 32);
    CHECK_EQ_MEM(test, recipient.recipient_mark_hash, 32, ready.sender_hash, 32);
    CHECK(test, telegram_in_bench_all_outputs_lack("2002"));
}

static void t_group_message_with_negative_chat_id(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":12,\"message\":{\"message_id\":33,\"date\":1700000060,"
        "\"chat\":{\"id\":-100555666,\"type\":\"supergroup\"},\"from\":{\"id\":777},\"text\":\"group text\"}}]}";
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(-100555666) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 13);
    CHECK(test, telegram_in_bench_all_outputs_lack("group text"));
}

static void t_channel_post_without_from_accepted(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":20,\"channel_post\":{\"message_id\":8,\"date\":1700000070,"
        "\"chat\":{\"id\":-100888999,\"type\":\"channel\"},\"caption\":\"channel caption\"}}]}";
    ev_head head;
    const unsigned char *payload = NULL;
    sources_message_ready ready;
    uint8_t zero[SOURCES_HASH_BYTES] = {0};
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(-100888999) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&ready, payload, sizeof ready);
    CHECK_EQ_U64(test, ready.text_bytes, 15);
    CHECK(test, memcmp(ready.sender_hash, zero, SOURCES_HASH_BYTES) != 0);
    CHECK(test, telegram_in_bench_all_outputs_lack("channel caption"));
}

static void t_reply_threading_shares_thread_key(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":30,\"message\":{\"message_id\":101,\"date\":1700000080,"
        "\"chat\":{\"id\":-100222,\"type\":\"supergroup\"},\"from\":{\"id\":11},"
        "\"reply_to_message\":{\"message_id\":100},\"text\":\"first reply\"}},"
        "{\"update_id\":31,\"message\":{\"message_id\":102,\"date\":1700000081,"
        "\"chat\":{\"id\":-100222,\"type\":\"supergroup\"},\"from\":{\"id\":12},"
        "\"reply_to_message\":{\"message_id\":100},\"text\":\"second reply\"}}]}";
    ev_head head;
    const unsigned char *payload = NULL;
    sources_message_ready first;
    sources_message_ready second;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(-100222) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 2);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload));
    memcpy(&first, payload, sizeof first);
    CHECK(test, telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 1, &head, &payload));
    memcpy(&second, payload, sizeof second);
    CHECK_EQ_MEM(test, first.thread_key_hash, 32, second.thread_key_hash, 32);
    CHECK(test, memcmp(first.ext_id_hash, second.ext_id_hash, 32) != 0);
    CHECK(test, memcmp(first.sender_hash, second.sender_hash, 32) != 0);
}

static void t_message_without_text_dropped_and_counted(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":40,\"message\":{\"message_id\":50,\"date\":1700000090,"
        "\"chat\":{\"id\":3003,\"type\":\"private\"},\"from\":{\"id\":3003},\"sticker\":{\"id\":1}}}]}";
    telegram_in_counts counts;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(3003) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 41);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, counts.updates, 1);
    CHECK_EQ_U64(test, counts.no_text, 1);
    CHECK_EQ_U64(test, counts.dropped, 1);
}

static void t_unsupported_update_kind_dropped_and_advances_offset(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":50,\"edited_message\":{\"message_id\":51,"
        "\"chat\":{\"id\":3003,\"type\":\"private\"},\"text\":\"edited secret\"}}]}";
    telegram_in_counts counts;
    CHECK(test, telegram_in_bench_open() && telegram_in_bench_add_chat(3003) && telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 51);
    counts = telegram_in_last_counts(telegram_in_bench_poll());
    CHECK_EQ_U64(test, counts.updates, 1);
    CHECK_EQ_U64(test, counts.dropped, 1);
    CHECK(test, telegram_in_bench_all_outputs_lack("edited secret"));
}

CTEST_SUITE("telegram_in_parse",
            {"chat_off_allow_list_dropped_and_counted", t_chat_off_allow_list_dropped_and_counted},
            {"direct_message_accepted_with_text_span", t_direct_message_accepted_with_text_span},
            {"direct_message_emits_recipient_blob_ref", t_direct_message_emits_recipient_blob_ref},
            {"group_message_with_negative_chat_id", t_group_message_with_negative_chat_id},
            {"channel_post_without_from_accepted", t_channel_post_without_from_accepted},
            {"reply_threading_shares_thread_key", t_reply_threading_shares_thread_key},
            {"message_without_text_dropped_and_counted", t_message_without_text_dropped_and_counted},
            {"unsupported_update_kind_dropped_and_advances_offset",
             t_unsupported_update_kind_dropped_and_advances_offset})
