#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static char path_room[CRED_PATH_MAX];
static posting_content_view plain_content;
static posting_content_view photo_content;
static char plain_text[EDITORIAL_TEXT_MAX];
static char photo_text[EDITORIAL_TEXT_MAX];

static void check_no_token_for_go(ctest_t *test, const posting_content_view *content, const outcall_go *event) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request fixed;
    tg_req_parts parts;
    core_str_t filled;
    tg_fill_cfg has_tok = {CRED_PATH_MAX, sizeof path_room, tg_fx_fake_token, path_room};
    tg_fill_cfg no_tok = {CRED_PATH_MAX, sizeof path_room, NULL, path_room};
    tg_bench_set_content(content);
    CHECK(test, tg_bench_send_go(event));
    CHECK_EQ_U64(test, tg_bench_outputs(), 1);
    CHECK(test, tg_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !tg_bench_contains(payload, head.len, tg_fx_fake_token));
    CHECK(test, !tg_bench_contains(payload, head.len, "FAKE_BOT_TOKEN"));
    CHECK(test, tg_bench_contains(payload, head.len, "TELEGRAM_BOT_TOKEN"));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.auth_bytes, 0);
    CHECK_EQ_U64(test, fixed.capture_bytes, 0);
    CHECK(test, tg_bench_parts_of(&fixed, payload + sizeof fixed, head.len - (uint32_t)sizeof fixed, &parts));
    CHECK_EQ_U64(test, tg_bench_fill(parts.path, &has_tok, &filled), CRED_OK);
    CHECK(test, tg_bench_contains(filled.ptr, filled.len, tg_fx_fake_token));
    CHECK_EQ_U64(test, tg_bench_fill(parts.path, &no_tok, &filled), CRED_NO_SECRET);
}

static void t_no_token_bytes_in_any_emitted_event_for_all_five_methods(ctest_t *test) {
    outcall_go send_msg = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    outcall_go edit_msg = tg_bench_make_go(CHANNELS_OP_EDIT, "42");
    outcall_go del_msg = tg_bench_make_go(CHANNELS_OP_DELETE, "42");
    tg_bench_default_content(&plain_content, plain_text);
    tg_bench_default_content(&photo_content, photo_text);
    tg_bench_set_photo(&photo_content, tg_fx_photo_url);
    CHECK(test, tg_bench_open());
    check_no_token_for_go(test, &plain_content, &send_msg);
    check_no_token_for_go(test, &photo_content, &send_msg);
    check_no_token_for_go(test, &plain_content, &edit_msg);
    check_no_token_for_go(test, &photo_content, &edit_msg);
    check_no_token_for_go(test, &plain_content, &del_msg);
}

static void check_key_of(ctest_t *test, const outcall_go *event, uint8_t account) {
    ev_head head;
    const unsigned char *payload = NULL;
    plain_content.account = account;
    tg_bench_set_content(&plain_content);
    CHECK(test, tg_bench_send_go(event));
    CHECK_EQ_U64(test, tg_bench_outputs(), 1);
    CHECK(test, tg_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, tg_bench_contains(payload, head.len, "TELEGRAM_BOT_TOKEN"));
    CHECK(test, tg_bench_contains(payload, head.len, "TELEGRAM_BOT_TOKEN_TEST") == (account == EDITORIAL_ACCOUNT_TEST));
}

static void t_each_account_has_its_own_key_for_every_operation(ctest_t *test) {
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_EDIT, CHANNELS_OP_DELETE};
    tg_bench_default_content(&plain_content, plain_text);
    CHECK(test, tg_bench_open());
    for (size_t index = 0; index < sizeof operations / sizeof operations[0]; index++) {
        outcall_go event = tg_bench_make_go(operations[index], operations[index] == CHANNELS_OP_SEND ? NULL : "42");
        check_key_of(test, &event, EDITORIAL_ACCOUNT_TEST);
        check_key_of(test, &event, EDITORIAL_ACCOUNT_LIVE);
    }
}

CTEST_SUITE("telegram_request_secret",
            {"each_account_has_its_own_key_for_every_operation", t_each_account_has_its_own_key_for_every_operation},
            {"no_token_bytes_in_any_emitted_event_for_all_five_methods",
             t_no_token_bytes_in_any_emitted_event_for_all_five_methods})
