#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"

static const char key_page[] =
    "{\"reviews\":[{\"reviewId\":\"rv-fake-1\","
    "\"name\":\"accounts/100001/locations/200002/reviews/rv-fake-1\","
    "\"starRating\":\"FIVE\",\"comment\":\"guest words\",\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
static const char key_asked[] = "grant_type=refresh_token&client_id=FAKE_REVIEWS_CLIENT_ID"
                                "&client_secret=FAKE_REVIEWS_CLIENT_SECRET&refresh_token=FAKE_REVIEWS_REFRESH_TOKEN";

static uint8_t key_thread[16];
static uint8_t key_reply[16];

static bool key_wait(uint32_t seconds) {
    for (uint32_t second = 0; second < seconds; second++) {
        if (!actor_bench_tick(1U)) return false;
    }
    return true;
}

static bool key_poll(uint32_t seconds) { return actor_bench_tick(seconds) && key_wait(4U); }

static bool key_open(void) { return actor_bench_open_without_key() && actor_bench_set_numbers(); }

static bool key_open_after_a_poll(void) {
    return actor_bench_open_fresh() && actor_bench_set_numbers() && key_poll(0U) &&
           actor_bench_twin()->review_poll_calls == 1U && actor_bench_restart_without_key();
}

static bool key_approve(uint8_t tag) {
    actor_draft_spec spec = {.thread_id = key_thread, .nonce_tag = tag, .author_kind = 1, .text = "Thank you"};
    uint8_t text_hash[32];
    return actor_bench_draft(&spec, key_reply, text_hash) && actor_bench_approve(key_reply, text_hash) &&
           key_wait(4U);
}

static bool key_seed(uint8_t tag) {
    actor_seed_spec spec = {.channel = 2, .tag = tag, .store_blob = true, .chat_text = "rv-0001"};
    return actor_bench_seed_thread(&spec, key_thread);
}

static uint8_t key_reply_state(void) { return mail_replies_find(actor_bench_replies_state(), key_reply)->state; }

static void t_the_first_poll_fetches_its_key_with_the_names_of_the_posts(ctest_t *test) {
    CHECK(test, key_open());
    actor_bench_twin()->review_poll_body = key_page;
    CHECK(test, key_poll(0U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_token_body, key_asked);
    CHECK_EQ_U64(test, actor_bench_twin()->review_poll_calls, 1);
    CHECK_EQ_U64(test, actor_bench_messages_state()->message_count, 1);
    CHECK(test, actor_bench_log_lacks("FAKE_REVIEWS_ACCESS_TOKEN"));
    CHECK(test, actor_bench_log_lacks("FAKE_REVIEWS_CLIENT_SECRET"));
    CHECK(test, actor_bench_log_lacks("FAKE_REVIEWS_REFRESH_TOKEN"));
}

static void t_an_approved_reply_fetches_its_key_and_is_sent_once(ctest_t *test) {
    CHECK(test, key_open_after_a_poll());
    CHECK(test, key_seed(0x41U));
    CHECK(test, key_approve(0x51U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_auth, "Bearer FAKE_REVIEWS_ACCESS_TOKEN_101");
    CHECK_EQ_U64(test, key_reply_state(), 4);
    CHECK(test, actor_bench_tick(60U));
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
}

static void t_a_reply_with_an_old_key_fetches_a_new_one(ctest_t *test) {
    CHECK(test, actor_bench_open_fresh() && actor_bench_set_numbers());
    actor_bench_twin()->reply_scripts[0] = (actor_twin_script){.outcome = HTTPS_ANSWERED, .status = 401,
                                                              .exchanged = 1U, .body = "{\"error\":{\"code\":401}}"};
    actor_bench_twin()->reply_script_count = 1U;
    CHECK(test, key_seed(0x42U));
    CHECK(test, key_approve(0x52U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 2);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_auth, "Bearer FAKE_REVIEWS_ACCESS_TOKEN_101");
    CHECK_EQ_U64(test, key_reply_state(), 4);
}

static void t_a_refused_key_fails_the_reply_and_sends_nothing(ctest_t *test) {
    CHECK(test, key_open_after_a_poll());
    actor_bench_twin()->token_refusal = 1U;
    CHECK(test, key_seed(0x43U));
    CHECK(test, key_approve(0x53U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, key_reply_state(), 5);
    CHECK_EQ_U64(test, mail_replies_find(actor_bench_replies_state(), key_reply)->fail_reason, 3);
}

static void key_check(ctest_t *test, uint32_t token_calls, const char *bearer) {
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, token_calls);
    CHECK_EQ_STR(test, actor_bench_twin()->last_reply_auth, bearer);
    CHECK_EQ_U64(test, key_reply_state(), 4);
}

static void t_the_reader_and_the_sender_share_one_key_over_a_restart(ctest_t *test) {
    CHECK(test, key_open());
    CHECK(test, key_seed(0x44U));
    CHECK(test, key_poll(0U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 1);
    CHECK(test, key_approve(0x54U));
    key_check(test, 1U, "Bearer FAKE_REVIEWS_ACCESS_TOKEN_101");
    CHECK(test, actor_bench_restart_without_key());
    CHECK(test, key_seed(0x45U));
    CHECK(test, key_approve(0x55U));
    key_check(test, 2U, "Bearer FAKE_REVIEWS_ACCESS_TOKEN_102");
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 2);
    CHECK(test, key_poll(3600U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 2);
    CHECK_EQ_U64(test, actor_bench_twin()->review_poll_calls, 2);
}

static void t_the_reader_and_the_sender_may_ask_in_the_same_second(ctest_t *test) {
    CHECK(test, key_open());
    CHECK(test, key_seed(0x47U));
    CHECK(test, key_approve(0x57U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 2);
    CHECK_EQ_U64(test, actor_bench_twin()->review_poll_calls, 1);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 1);
    CHECK_EQ_U64(test, key_reply_state(), 4);
}

static void t_without_the_numbers_no_call_leaves(ctest_t *test) {
    CHECK(test, actor_bench_open_without_key());
    CHECK(test, actor_bench_tick(0U) && key_poll(3600U));
    CHECK(test, key_seed(0x46U));
    CHECK(test, key_approve(0x56U));
    CHECK_EQ_U64(test, actor_bench_twin()->token_calls, 0);
    CHECK_EQ_U64(test, actor_bench_twin()->review_poll_calls, 0);
    CHECK_EQ_U64(test, actor_bench_twin()->reply_calls, 0);
    CHECK_EQ_U64(test, key_reply_state(), 5);
}

CTEST_SUITE("inbox_reviews_key",
            {"the_first_poll_fetches_its_key_with_the_names_of_the_posts",
             t_the_first_poll_fetches_its_key_with_the_names_of_the_posts},
            {"an_approved_reply_fetches_its_key_and_is_sent_once", t_an_approved_reply_fetches_its_key_and_is_sent_once},
            {"a_reply_with_an_old_key_fetches_a_new_one", t_a_reply_with_an_old_key_fetches_a_new_one},
            {"a_refused_key_fails_the_reply_and_sends_nothing", t_a_refused_key_fails_the_reply_and_sends_nothing},
            {"the_reader_and_the_sender_share_one_key_over_a_restart",
             t_the_reader_and_the_sender_share_one_key_over_a_restart},
            {"the_reader_and_the_sender_may_ask_in_the_same_second",
             t_the_reader_and_the_sender_may_ask_in_the_same_second},
            {"without_the_numbers_no_call_leaves", t_without_the_numbers_no_call_leaves})
