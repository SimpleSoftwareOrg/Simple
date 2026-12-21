#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_in/tests/hooks_in_bench.h"

static const char hooks_in_recipient_page_comment[] =
    "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_rcpt\",\"time\":1700000100,"
    "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"cmt_rcpt_1\","
    "\"post_id\":\"post_rcpt_1\",\"from\":{\"id\":\"guest_rcpt_1\"},"
    "\"message\":\"recipient comment\",\"created_time\":1700000140}}]}]}";
static const char hooks_in_recipient_page_dm[] =
    "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_rcpt\",\"time\":1700000100,"
    "\"messaging\":[{\"sender\":{\"id\":\"guest_dm_rcpt\"},\"recipient\":{\"id\":\"page_acct_rcpt\"},"
    "\"timestamp\":1700000140000,\"message\":{\"mid\":\"mid_rcpt\",\"text\":\"dm recipient\"}}]}]}";
static const char hooks_in_recipient_ig_comment[] =
    "{\"object\":\"instagram\",\"entry\":[{\"id\":\"ig_acct_rcpt\",\"time\":1700000100,"
    "\"changes\":[{\"field\":\"comments\",\"value\":{\"id\":\"ig_cmt_rcpt_1\","
    "\"media\":{\"id\":\"media_rcpt_1\"},\"from\":{\"id\":\"guest_ig_rcpt\"},"
    "\"text\":\"ig recipient comment\"}}]}]}";
static const char hooks_in_recipient_ig_dm[] =
    "{\"object\":\"instagram\",\"entry\":[{\"id\":\"ig_acct_rcpt\",\"time\":1700000100,"
    "\"messaging\":[{\"sender\":{\"id\":\"guest_ig_dm_rcpt\"},\"recipient\":{\"id\":\"ig_acct_rcpt\"},"
    "\"timestamp\":1700000140000,\"message\":{\"mid\":\"mid_ig_rcpt\",\"text\":\"ig dm recipient\"}}]}]}";

typedef struct hooks_in_recipient_case {
    const char *account;
    const char *body;
    const char *recipient_id;
    const char *guest_id;
    uint8_t product;
    uint8_t expect_channel;
} hooks_in_recipient_case;

static void hooks_in_recipient_check(ctest_t *test, const hooks_in_recipient_case *spec) {
    sources_message_ready ready;
    sources_recipient_blob recipient;
    uint8_t expect_hash[SOURCES_HASH_BYTES];
    uint8_t expect_mark[SOURCES_HASH_BYTES];
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(spec->product, spec->account));
    CHECK(test, hooks_in_bench_deliver_json(spec->product, 1700000200, spec->body, NULL));
    CHECK(test, hooks_in_bench_read_ready(0, &ready));
    CHECK(test, hooks_in_bench_read_recipient(0, &recipient));
    CHECK(test, sha256_of(spec->recipient_id, strlen(spec->recipient_id), expect_hash));
    CHECK(test, hooks_in_account_hash(core_str_from_cstr(spec->guest_id), expect_mark));
    CHECK_EQ_U64(test, recipient.channel, spec->expect_channel);
    CHECK_EQ_U64(test, recipient.blob_bytes, strlen(spec->recipient_id));
    CHECK_EQ_MEM(test, recipient.thread_key_hash, 32, ready.thread_key_hash, 32);
    CHECK_EQ_MEM(test, recipient.recipient_mark_hash, 32, expect_mark, 32);
    CHECK_EQ_MEM(test, recipient.blob_hash, 32, expect_hash, 32);
    CHECK(test, hooks_in_bench_refold());
}

static void t_page_comment_emits_recipient_blob_long_for_comment_id(ctest_t *test) {
    hooks_in_recipient_case spec = {.account = "page_acct_rcpt", .body = hooks_in_recipient_page_comment,
                                    .recipient_id = "cmt_rcpt_1", .guest_id = "guest_rcpt_1",
                                    .product = 1, .expect_channel = 4};
    hooks_in_recipient_check(test, &spec);
}

static void t_page_message_emits_recipient_blob_long(ctest_t *test) {
    hooks_in_recipient_case spec = {.account = "page_acct_rcpt", .body = hooks_in_recipient_page_dm,
                                    .recipient_id = "guest_dm_rcpt", .guest_id = "guest_dm_rcpt",
                                    .product = 1, .expect_channel = 3};
    hooks_in_recipient_check(test, &spec);
}

static void t_instagram_comment_emits_recipient_blob_long(ctest_t *test) {
    hooks_in_recipient_case spec = {.account = "ig_acct_rcpt", .body = hooks_in_recipient_ig_comment,
                                    .recipient_id = "ig_cmt_rcpt_1", .guest_id = "guest_ig_rcpt",
                                    .product = 2, .expect_channel = 6};
    hooks_in_recipient_check(test, &spec);
}

static void t_instagram_message_emits_recipient_blob_long(ctest_t *test) {
    hooks_in_recipient_case spec = {.account = "ig_acct_rcpt", .body = hooks_in_recipient_ig_dm,
                                    .recipient_id = "guest_ig_dm_rcpt", .guest_id = "guest_ig_dm_rcpt",
                                    .product = 2, .expect_channel = 5};
    hooks_in_recipient_check(test, &spec);
}

static void hooks_in_recipient_check_bad(ctest_t *test, uint8_t product, const char *account, const char *body) {
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(product, account));
    CHECK(test, hooks_in_bench_deliver_json(product, 1700000200, body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 0);
}

static void hooks_in_recipient_unlawful_case(ctest_t *test, const char *comment_id) {
    static char body[512];
    static const char prefix[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_bad\",\"time\":1700000100,"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"";
    static const char suffix[] =
        "\",\"post_id\":\"post_bad\",\"from\":{\"id\":\"guest_bad\"},\"message\":\"bad id\"}}]}]}";
    size_t cursor = 0U;
    memcpy(body + cursor, prefix, sizeof prefix - 1U);
    cursor += sizeof prefix - 1U;
    memcpy(body + cursor, comment_id, strlen(comment_id));
    cursor += strlen(comment_id);
    memcpy(body + cursor, suffix, strlen(suffix) + 1U);
    hooks_in_recipient_check_bad(test, 1, "page_acct_bad", body);
}

static char hooks_in_recipient_long_id[130];

static void t_unlawful_comment_ids_emit_no_recipient(ctest_t *test) {
    static char long_body[512];
    static const char prefix[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"page_acct_bad\",\"time\":1700000100,"
        "\"changes\":[{\"field\":\"feed\",\"value\":{\"comment_id\":\"";
    static const char suffix[] =
        "\",\"post_id\":\"post_bad\",\"from\":{\"id\":\"guest_bad\"},\"message\":\"bad\"}}]}]}";
    size_t cursor = 0U;
    memset(hooks_in_recipient_long_id, 'a', 129U);
    hooks_in_recipient_long_id[129] = '\0';
    hooks_in_recipient_unlawful_case(test, "cmt/bad");
    hooks_in_recipient_unlawful_case(test, "cmt%2Fbad");
    hooks_in_recipient_unlawful_case(test, "..");
    memcpy(long_body + cursor, prefix, sizeof prefix - 1U);
    cursor += sizeof prefix - 1U;
    memcpy(long_body + cursor, hooks_in_recipient_long_id, 129U);
    cursor += 129U;
    memcpy(long_body + cursor, suffix, sizeof suffix);
    CHECK(test, hooks_in_bench_open());
    CHECK(test, hooks_in_bench_set_one_account(1, "page_acct_bad"));
    CHECK(test, hooks_in_bench_deliver_json(1, 1700000200, long_body, NULL));
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, hooks_in_bench_count_kind(SOURCES_RECIPIENT_BLOB_LONG), 0);
}

CTEST_SUITE("hooks_in_recipient",
            {"page_comment_emits_recipient_blob_long_for_comment_id",
             t_page_comment_emits_recipient_blob_long_for_comment_id},
            {"page_message_emits_recipient_blob_long",
             t_page_message_emits_recipient_blob_long},
            {"instagram_comment_emits_recipient_blob_long",
             t_instagram_comment_emits_recipient_blob_long},
            {"instagram_message_emits_recipient_blob_long",
             t_instagram_message_emits_recipient_blob_long},
            {"unlawful_comment_ids_emit_no_recipient",
             t_unlawful_comment_ids_emit_no_recipient})
