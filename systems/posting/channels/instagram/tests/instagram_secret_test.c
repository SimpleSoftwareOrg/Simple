#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view view;
static bench_request_buf req;
static char fill_room[BENCH_CRED_OUT_CAP];

static void check_no_secret_bytes(ctest_t *test, const bench_request_buf *buf) {
    CHECK(test, !ig_bench_contains(buf->tail, buf->dest.tail_bytes, bench_fake_token));
    CHECK(test, !ig_bench_contains(buf->tail, buf->dest.tail_bytes, bench_fake_user_id));
    CHECK(test, ig_bench_contains(buf->tail, buf->dest.tail_bytes, "IG_ACCESS_TOKEN"));
}

static void t_no_credential_or_user_id_in_any_request(ctest_t *test) {
    outcall_go step1 = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_go state = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_42");
    outcall_go step2 = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_42");
    outcall_go list = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    bench_init_view(&view, bench_fake_image_url, "Test caption");
    CHECK_EQ_I64(test, bench_build(&view, &step1, &req), INSTAGRAM_REFUSE_NONE);
    check_no_secret_bytes(test, &req);
    CHECK(test, ig_bench_contains(req.tail, req.dest.tail_bytes, "IG_USER_ID"));
    CHECK_EQ_I64(test, bench_build(NULL, &state, &req), INSTAGRAM_REFUSE_NONE);
    check_no_secret_bytes(test, &req);
    CHECK_EQ_I64(test, bench_build(&view, &step2, &req), INSTAGRAM_REFUSE_NONE);
    check_no_secret_bytes(test, &req);
    CHECK(test, ig_bench_contains(req.tail, req.dest.tail_bytes, "IG_USER_ID"));
    CHECK_EQ_I64(test, bench_build(NULL, &list, &req), INSTAGRAM_REFUSE_NONE);
    check_no_secret_bytes(test, &req);
    CHECK(test, ig_bench_contains(req.tail, req.dest.tail_bytes, "IG_USER_ID"));
}

static void t_auth_template_fills_bearer_and_refuses_when_missing(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    bench_secrets present = {.token = bench_fake_token, .user_id = bench_fake_user_id, .has_token = true, .has_user_id = true};
    bench_secrets missing = {.token = NULL, .user_id = bench_fake_user_id, .has_token = false, .has_user_id = true};
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.auth_tpl, CRED_AUTHORIZATION_MAX, &present, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("Bearer fake-ig-token-not-real-0001")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.auth_tpl, CRED_AUTHORIZATION_MAX, &missing, &dest), CRED_NO_SECRET);
}

static void t_path_template_refuses_when_user_id_missing(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    bench_secrets missing = {.token = bench_fake_token, .user_id = NULL, .has_token = true, .has_user_id = false};
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &missing, &dest), CRED_NO_SECRET);
}

CTEST_SUITE("instagram_secret",
            {"no_credential_or_user_id_in_any_request", t_no_credential_or_user_id_in_any_request},
            {"auth_template_fills_bearer_and_refuses_when_missing",
             t_auth_template_fills_bearer_and_refuses_when_missing},
            {"path_template_refuses_when_user_id_missing", t_path_template_refuses_when_user_id_missing})
