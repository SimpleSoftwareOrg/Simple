#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static core_str_t fake_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    (void)taken;
    if (core_str_eq(name, core_str_from_cstr("TELEGRAM_BOT_TOKEN"))) {
        return core_str_from_cstr("000000:FAKE_TOKEN_NOT_REAL_999");
    }
    return (core_str_t){NULL, 0};
}

static bool run_request_step(bench_req_parts *parts) {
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

static bool no_sensitive_bytes_in_outputs(void) {
    static const char *const forbidden[] = {
        "PRIVATE_GUEST_PHRASE_XYZ",
        "UNLISTED_CAPTION_SECRET_ABC",
        "000000:FAKE_TOKEN_NOT_REAL_999",
        "-100444555",
        "-100666777",
        "888777",
    };
    for (size_t index = 0; index < sizeof forbidden / sizeof forbidden[0]; index++) {
        if (!telegram_in_bench_all_outputs_lack(forbidden[index])) return false;
    }
    return true;
}

static bool fill_path_matches_expected(core_str_t path_template) {
    static char filled_room[CRED_PATH_MAX];
    core_buf_t filled_buf;
    cred_source source = {.lookup = fake_lookup};
    cred_filled filled = {.out = &filled_buf, .most = sizeof filled_room};
    if (!core_buf_init(&filled_buf, filled_room, sizeof filled_room)) return false;
    if (cred_fill(path_template, &source, &filled) != CRED_OK) return false;
    return core_str_eq(core_buf_str(&filled_buf),
                       core_str_from_cstr("/bot000000:FAKE_TOKEN_NOT_REAL_999/getUpdates"));
}

static bool open_allowed_and_tick(int64_t chat_id) {
    return telegram_in_bench_open() && telegram_in_bench_add_chat(chat_id) && telegram_in_bench_tick(BENCH_BASE_TIME_S);
}

static bench_req_parts req_parts;

static void t_no_token_or_message_text_in_any_emitted_event(ctest_t *test) {
    static const char body[] =
        "{\"ok\":true,\"result\":["
        "{\"update_id\":100,\"message\":{\"message_id\":55,\"date\":1700000200,"
        "\"chat\":{\"id\":-100444555,\"type\":\"supergroup\"},\"from\":{\"id\":888777},"
        "\"text\":\"PRIVATE_GUEST_PHRASE_XYZ\"}},"
        "{\"update_id\":101,\"channel_post\":{\"message_id\":56,\"date\":1700000201,"
        "\"chat\":{\"id\":-100666777,\"type\":\"channel\"},"
        "\"caption\":\"UNLISTED_CAPTION_SECRET_ABC\"}}]}";
    CHECK(test, open_allowed_and_tick(-100444555));
    CHECK(test, no_sensitive_bytes_in_outputs());
    CHECK(test, run_request_step(&req_parts));
    CHECK(test, no_sensitive_bytes_in_outputs());
    CHECK(test, fill_path_matches_expected(req_parts.path));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK(test, no_sensitive_bytes_in_outputs());
    CHECK(test, telegram_in_bench_refold());
}

CTEST_SUITE("telegram_in_privacy",
            {"no_token_or_message_text_in_any_emitted_event",
             t_no_token_or_message_text_in_any_emitted_event})
