#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static char path_room[CRED_PATH_MAX];
static telegram_content plain_content;
static telegram_content photo_content;

static void check_no_token_for_go(ctest_t *test, const telegram_content *content, const outcall_go *event) {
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
    tg_bench_default_content(&plain_content);
    tg_bench_default_content(&photo_content);
    photo_content.has_photo = 1u;
    photo_content.photo_url_bytes = strlen(tg_fx_photo_url) & UINT16_MAX;
    memcpy(photo_content.photo_url, tg_fx_photo_url, photo_content.photo_url_bytes);
    CHECK(test, tg_bench_open());
    check_no_token_for_go(test, &plain_content, &send_msg);
    check_no_token_for_go(test, &photo_content, &send_msg);
    check_no_token_for_go(test, &plain_content, &edit_msg);
    check_no_token_for_go(test, &photo_content, &edit_msg);
    check_no_token_for_go(test, &plain_content, &del_msg);
}

CTEST_SUITE("telegram_request_secret",
            {"no_token_bytes_in_any_emitted_event_for_all_five_methods",
             t_no_token_bytes_in_any_emitted_event_for_all_five_methods})
