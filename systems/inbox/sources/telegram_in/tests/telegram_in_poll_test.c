#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static bool step_want_to_request(bench_req_parts *parts) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_want want;
    outcall_go go_event;
    if (!telegram_in_bench_find_kind(SOURCES_OUTCALL_WANT, 0, &head, &payload)) return false;
    memcpy(&want, payload, sizeof want);
    memset(&go_event, 0, sizeof go_event);
    go_event.call = want.call;
    go_event.service = want.service;
    go_event.operation = want.operation;
    go_event.budget_ms = want.budget_ms;
    go_event.attempt = 1;
    memcpy(go_event.arg, want.arg, sizeof go_event.arg);
    if (!telegram_in_bench_go(&go_event)) return false;
    if (!telegram_in_bench_find_kind(SOURCES_OUTCALL_REQUEST, 0, &head, &payload)) return false;
    return telegram_in_bench_unpack_request(payload, head.len, parts);
}

static bool fill_allow_to_cap(void) {
    for (int64_t chat = 1; chat <= 64; chat++) {
        if (!telegram_in_bench_add_chat(chat)) return false;
    }
    return true;
}

static void t_message_ready_matches_mail_receive_layout(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_message_ready), sizeof(mail_receive_message));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, ext_id_hash), offsetof(mail_receive_message, ext_id_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, thread_key_hash),
                 offsetof(mail_receive_message, thread_key_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, text_hash), offsetof(mail_receive_message, text_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, sender_hash), offsetof(mail_receive_message, sender_hash));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, text_bytes), offsetof(mail_receive_message, text_bytes));
    CHECK_EQ_U64(test, offsetof(sources_message_ready, channel), offsetof(mail_receive_message, channel));
}

static void t_defaults_and_limits_pinned(ctest_t *test) {
    sources_settings_set settings;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_poll_settings(telegram_in_bench_poll(), &settings));
    CHECK_EQ_U64(test, settings.period_s, 60);
    CHECK_EQ_U64(test, settings.timeout_s, 0);
    CHECK_EQ_U64(test, settings.limit, 20);
    CHECK_EQ_U64(test, settings.channel, 1);
    CHECK_EQ_U64(test, SOURCES_PERIOD_MIN_S, 10);
    CHECK_EQ_U64(test, SOURCES_PERIOD_MAX_S, 86400);
    CHECK_EQ_U64(test, SOURCES_TIMEOUT_MAX_S, 60);
    CHECK_EQ_U64(test, SOURCES_LIMIT_MIN, 1);
    CHECK_EQ_U64(test, SOURCES_LIMIT_MAX, 64);
    CHECK_EQ_U64(test, SOURCES_ALLOW_CAP, 64);
    CHECK_EQ_U64(test, SOURCES_RETRY_AFTER_MAX_S, 3600);
}

static void t_first_poll_starts_and_builds_request(ctest_t *test) {
    bench_req_parts parts;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_in_flight(telegram_in_bench_poll()));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_POLL_STARTED), 1);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
    CHECK(test, step_want_to_request(&parts));
    CHECK(test, core_str_eq(parts.method, core_str_from_cstr("POST")));
    CHECK(test, core_str_eq(parts.host, core_str_from_cstr("api.telegram.org")));
    CHECK(test, core_str_eq(parts.content_type, core_str_from_cstr("application/json")));
    CHECK_EQ_U64(test, parts.fixed.to_blob, 1);
    CHECK_EQ_I64(test, cred_check(parts.body), CRED_OK);
    CHECK_EQ_MEM(test, parts.body.ptr, parts.body.len,
                 "\x01\x00\x50\x00{\"offset\":0,\"limit\":20,\"timeout\":0,"
                 "\"allowed_updates\":[\"message\",\"channel_post\"]}", 84);
    CHECK_EQ_I64(test, cred_check(parts.path), CRED_OK);
}

static void t_one_call_in_flight_at_a_time(ctest_t *test) {
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_in_flight(telegram_in_bench_poll()));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 120));
    CHECK_EQ_U64(test, telegram_in_bench_outputs(), 0);
    CHECK(test, telegram_in_bench_done(OUTCALL_OUTCOME_OK, 0));
    CHECK(test, !telegram_in_in_flight(telegram_in_bench_poll()));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 179));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S + 180));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OUTCALL_WANT), 1);
}

static void t_allow_list_add_remove_and_capacity(ctest_t *test) {
    uint8_t hash[SOURCES_HASH_BYTES];
    CHECK(test, telegram_in_bench_open());
    CHECK(test, fill_allow_to_cap());
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 64);
    CHECK(test, telegram_in_bench_add_chat(65));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 64);
    CHECK(test, telegram_in_chat_hash(65, hash));
    CHECK(test, !telegram_in_chat_allowed(telegram_in_bench_poll(), hash));
    CHECK(test, telegram_in_chat_hash(1, hash));
    CHECK(test, telegram_in_chat_allowed(telegram_in_bench_poll(), hash));
    CHECK(test, telegram_in_bench_remove_chat(1));
    CHECK_EQ_U64(test, telegram_in_allow_count(telegram_in_bench_poll()), 63);
    CHECK(test, !telegram_in_chat_allowed(telegram_in_bench_poll(), hash));
}

static void t_idle_poll_stored_bytes_measured(ctest_t *test) {
    bench_req_parts parts;
    uint32_t start_bytes;
    uint32_t req_bytes;
    uint32_t ans_bytes;
    uint32_t done_bytes;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    start_bytes = telegram_in_bench_stored_bytes_of_outputs();
    CHECK(test, step_want_to_request(&parts));
    req_bytes = telegram_in_bench_stored_bytes_of_outputs();
    CHECK(test, telegram_in_bench_answer_inline(200, "{\"ok\":true,\"result\":[]}"));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    ans_bytes = telegram_in_bench_stored_bytes_of_outputs();
    CHECK(test, telegram_in_bench_done(OUTCALL_OUTCOME_OK, 0));
    done_bytes = telegram_in_bench_stored_bytes_of_outputs();
    CHECK_EQ_U64(test, start_bytes, 240);
    CHECK_EQ_U64(test, ans_bytes, 200);
    CHECK_EQ_U64(test, done_bytes, 56);
    CHECK_EQ_U64(test, req_bytes, 280);
}

static bool poll_once_ready(const char *body, sources_message_ready *out_ready) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!telegram_in_bench_open() || !telegram_in_bench_add_chat(1001) || !telegram_in_bench_tick(BENCH_BASE_TIME_S)) return false;
    if (!telegram_in_bench_answer_inline(200, body)) return false;
    if (!telegram_in_bench_find_kind(SOURCES_MESSAGE_READY, 0, &head, &payload)) return false;
    memcpy(out_ready, payload, sizeof *out_ready);
    return true;
}

static void t_restart_between_answer_and_offset_replays_idempotently(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":42,\"message\":{\"message_id\":7,\"date\":1700000100,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"hello fake\"}}]}";
    sources_message_ready first_ready;
    sources_message_ready second_ready;
    CHECK(test, poll_once_ready(body, &first_ready));
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 43);
    CHECK(test, poll_once_ready(body, &second_ready));
    CHECK_EQ_MEM(test, &first_ready, sizeof first_ready, &second_ready, sizeof second_ready);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 43);
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
}

CTEST_SUITE("telegram_in_poll",
            {"message_ready_matches_mail_receive_layout", t_message_ready_matches_mail_receive_layout},
            {"defaults_and_limits_pinned", t_defaults_and_limits_pinned},
            {"first_poll_starts_and_builds_request", t_first_poll_starts_and_builds_request},
            {"one_call_in_flight_at_a_time", t_one_call_in_flight_at_a_time},
            {"allow_list_add_remove_and_capacity", t_allow_list_add_remove_and_capacity},
            {"idle_poll_stored_bytes_measured", t_idle_poll_stored_bytes_measured},
            {"restart_between_answer_and_offset_replays_idempotently",
             t_restart_between_answer_and_offset_replays_idempotently})
