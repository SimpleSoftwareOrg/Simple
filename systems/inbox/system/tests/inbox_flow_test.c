#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench flow_bench;
static evwire_report flow_report;

static bool open_flow_bench(ctest_t *test) {
    if (!inbox_bench_open(&flow_bench, EVWIRE_STRICT, &flow_report)) return false;
    if (!inbox_bench_add_chat(&flow_bench, 1001)) return false;
    if (!inbox_bench_set_tg_settings(&flow_bench, 60, 0, 20)) return false;
    if (!inbox_bench_set_reviews_settings(&flow_bench, 3600, 7)) return false;
    CHECK(test, flow_bench.plan.built);
    return true;
}

static bool answer_tg_body(const char *body, uint16_t status, uint8_t in_blob) {
    const inbox_bench_req *req = inbox_bench_find_host(&flow_bench, "api.telegram.org",
                                                       flow_bench.request_count > 0 ? 0 : 99);
    for (uint32_t idx = flow_bench.request_count; idx > 0; idx--) {
        if (inbox_bench_req_host_is(&flow_bench.requests[idx - 1U], "api.telegram.org")) {
            req = &flow_bench.requests[idx - 1U];
            break;
        }
    }
    if (req == NULL) return false;
    inbox_bench_answer_spec spec = {.go_seq = req->fixed.go_seq, .body = body, .status = status,
                                    .driver_outcome = TELEGRAM_IN_DRIVER_ANSWERED, .in_blob = in_blob,
                                    .exchanged = 1};
    return inbox_bench_answer(&flow_bench, &spec);
}

static bool answer_rev_body(const char *body, uint16_t status, uint8_t in_blob) {
    const inbox_bench_req *req = NULL;
    for (uint32_t idx = flow_bench.request_count; idx > 0; idx--) {
        if (inbox_bench_req_host_is(&flow_bench.requests[idx - 1U], "mybusiness.googleapis.com")) {
            req = &flow_bench.requests[idx - 1U];
            break;
        }
    }
    if (req == NULL) return false;
    inbox_bench_answer_spec spec = {.go_seq = req->fixed.go_seq, .body = body, .status = status,
                                    .driver_outcome = REVIEWS_IN_DRIVER_ANSWERED, .in_blob = in_blob,
                                    .exchanged = 1};
    return inbox_bench_answer(&flow_bench, &spec);
}

static void t_telegram_poll_two_allowed_one_dropped_offset_once(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":10,\"message\":{\"message_id\":1,\"date\":1769940001,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"alpha fake one\"}},"
        "{\"update_id\":11,\"message\":{\"message_id\":2,\"date\":1769940002,"
        "\"chat\":{\"id\":9999,\"type\":\"private\"},\"from\":{\"id\":9999},\"text\":\"blocked fake two\"}},"
        "{\"update_id\":12,\"message\":{\"message_id\":3,\"date\":1769940003,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"gamma fake three\"}}]}";
    mail_waiting_counts waiting;
    telegram_in_counts counts;
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    waiting = mail_messages_waiting(inbox_bench_mail(&flow_bench), SOURCES_CHANNEL_TELEGRAM);
    counts = telegram_in_last_counts(inbox_bench_telegram(&flow_bench));
    CHECK_EQ_U64(test, waiting.new_count, 2);
    CHECK_EQ_U64(test, waiting.seen_count, 0);
    CHECK_EQ_U64(test, waiting.total, 2);
    CHECK_EQ_U64(test, counts.updates, 3);
    CHECK_EQ_U64(test, counts.accepted, 2);
    CHECK_EQ_U64(test, counts.dropped, 1);
    CHECK_EQ_I64(test, telegram_in_offset(inbox_bench_telegram(&flow_bench)), 13);
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, SOURCES_OFFSET_ADVANCED), 1);
    CHECK_EQ_U64(test, inbox_bench_outcall_blobs(&flow_bench)->by_outcome[0], 1);
}

static void t_review_and_edit_share_one_thread_with_two_records(ctest_t *test) {
    static const char first_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-fake-1\",\"reviewer\":{\"displayName\":\"Fake Person One\"},"
        "\"name\":\"accounts/101/locations/202/reviews/rv-fake-1\",\"starRating\":\"THREE\","
        "\"comment\":\"first fake review\",\"createTime\":\"2026-01-31T10:00:00Z\","
        "\"updateTime\":\"2026-01-31T12:00:00Z\"}]}";
    static const char edit_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-fake-1\",\"reviewer\":{\"displayName\":\"Fake Person One\"},"
        "\"name\":\"accounts/101/locations/202/reviews/rv-fake-1\",\"starRating\":\"FIVE\","
        "\"comment\":\"edited fake review\",\"createTime\":\"2026-01-31T10:00:00Z\","
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    uint8_t thread_key[SOURCES_HASH_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    const mail_message_slot *slots[4];
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_rev_body(first_body, 200, 1));
    CHECK(test, inbox_bench_tick(&flow_bench, 3600));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_rev_body(edit_body, 200, 1));
    CHECK(test, reviews_in_thread_hash(core_str_from_cstr("rv-fake-1"), thread_key));
    CHECK(test, mail_messages_derive_thread_id(SOURCES_CHANNEL_REVIEWS, thread_key, thread_id));
    CHECK_EQ_U64(test, mail_messages_thread(inbox_bench_mail(&flow_bench), thread_id, slots, 4), 2);
    CHECK_EQ_U64(test, inbox_bench_mail(&flow_bench)->thread_count, 1);
    CHECK_EQ_U64(test, inbox_bench_mail(&flow_bench)->message_count, 2);
}

static void t_person_marks_seen_and_answered_update_waiting(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":20,\"message\":{\"message_id\":21,\"date\":1769940010,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"question one\"}},"
        "{\"update_id\":21,\"message\":{\"message_id\":22,\"date\":1769940011,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"question two\"}}]}";
    uint8_t id_one[MAIL_ID_BYTES];
    mail_waiting_counts waiting;
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    memcpy(id_one, inbox_bench_mail(&flow_bench)->messages[0].message_id, MAIL_ID_BYTES);
    CHECK(test, inbox_bench_mark(&flow_bench, MAIL_MARK_SEEN, id_one, 7));
    waiting = mail_messages_waiting(inbox_bench_mail(&flow_bench), SOURCES_CHANNEL_TELEGRAM);
    CHECK_EQ_U64(test, waiting.new_count, 1);
    CHECK_EQ_U64(test, waiting.seen_count, 1);
    CHECK_EQ_U64(test, waiting.total, 2);
    CHECK(test, inbox_bench_mark(&flow_bench, MAIL_MARK_ANSWERED, id_one, 7));
    waiting = mail_messages_waiting(inbox_bench_mail(&flow_bench), SOURCES_CHANNEL_TELEGRAM);
    CHECK_EQ_U64(test, waiting.new_count, 1);
    CHECK_EQ_U64(test, waiting.seen_count, 0);
    CHECK_EQ_U64(test, waiting.total, 1);
}

static void t_retention_sweep_removes_text_refs_and_keeps_records(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":30,\"message\":{\"message_id\":31,\"date\":1769940020,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"expire soon fake\"}}]}";
    uint8_t text_hash[MAIL_HASH_BYTES];
    uint8_t msg_id[MAIL_ID_BYTES];
    uint8_t zero_hash[MAIL_HASH_BYTES] = {0};
    const mail_message_slot *slot;
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(body, 200, 1));
    if (inbox_bench_mail(&flow_bench)->message_count == 0) return;
    memcpy(msg_id, inbox_bench_mail(&flow_bench)->messages[0].message_id, MAIL_ID_BYTES);
    memcpy(text_hash, inbox_bench_mail(&flow_bench)->messages[0].text_hash, MAIL_HASH_BYTES);
    CHECK_EQ_U64(test, mail_messages_blob_fate(inbox_bench_mail(&flow_bench), text_hash), 1);
    CHECK(test, inbox_bench_tick(&flow_bench, 30U * 86400U - 1U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, MAIL_MESSAGE_REMOVED), 0);
    CHECK(test, inbox_bench_tick(&flow_bench, 2U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, MAIL_MESSAGE_REMOVED), 1);
    CHECK_EQ_U64(test, mail_messages_blob_fate(inbox_bench_mail(&flow_bench), text_hash), 0);
    slot = mail_messages_find(inbox_bench_mail(&flow_bench), msg_id);
    CHECK(test, slot != NULL);
    CHECK_EQ_U64(test, slot->state, 5);
    CHECK_EQ_U64(test, slot->text_bytes, 0);
    CHECK_EQ_MEM(test, slot->text_hash, 32, zero_hash, 32);
    CHECK(test, inbox_bench_tick(&flow_bench, 86400U));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&flow_bench, MAIL_MESSAGE_REMOVED), 1);
}

static void t_full_log_lacks_all_text_names_and_tokens(ctest_t *test) {
    static const char tg_body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":40,\"message\":{\"message_id\":41,\"date\":1769940030,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},"
        "\"text\":\"secret-tg-body-sentinel\"}}]}";
    static const char rev_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-priv\",\"reviewer\":{\"displayName\":\"Fake Display Sentinel\","
        "\"profilePhotoUrl\":\"https://img.example/fake.png\"},"
        "\"name\":\"accounts/101/locations/202/reviews/rv-priv\",\"starRating\":\"FOUR\","
        "\"comment\":\"secret-review-body-sentinel\","
        "\"reviewReply\":{\"comment\":\"secret-reply-sentinel\"},"
        "\"updateTime\":\"2026-02-01T08:00:00Z\"}]}";
    static const char *const forbidden[] = {
        "secret-tg-body-sentinel", "secret-review-body-sentinel", "secret-reply-sentinel",
        "Fake Display Sentinel", "fake-access-token", "TELEGRAM_BOT_TOKEN_VALUE",
        "https://img.example/fake.png"};
    CHECK(test, open_flow_bench(test));
    CHECK(test, inbox_bench_tick(&flow_bench, 0));
    CHECK(test, inbox_bench_tick(&flow_bench, 1));
    CHECK(test, answer_tg_body(tg_body, 200, 1));
    CHECK(test, answer_rev_body(rev_body, 200, 1));
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        CHECK(test, inbox_bench_log_lacks(&flow_bench, forbidden[index]));
    }
}

CTEST_SUITE("inbox_flow",
            {"telegram_poll_two_allowed_one_dropped_offset_once",
             t_telegram_poll_two_allowed_one_dropped_offset_once},
            {"review_and_edit_share_one_thread_with_two_records",
             t_review_and_edit_share_one_thread_with_two_records},
            {"person_marks_seen_and_answered_update_waiting",
             t_person_marks_seen_and_answered_update_waiting},
            {"retention_sweep_removes_text_refs_and_keeps_records",
             t_retention_sweep_removes_text_refs_and_keeps_records},
            {"full_log_lacks_all_text_names_and_tokens",
             t_full_log_lacks_all_text_names_and_tokens})
