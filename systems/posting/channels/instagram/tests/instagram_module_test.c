#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sends/tests/chan_sends_kit.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view view;
static posting_content_state pc_state;
static instagram_state state;
static bench_host host;

static void t_request_module_emits_request_and_refuses_edit(ctest_t *test) {
    outcall_go send_ev = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_go edit_ev = bench_make_go(CHANNELS_OP_EDIT, CHANNELS_STEP_SINGLE, "med_1");
    outcall_go other_ev = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 5, 1769889600);
    outcall_result res;
    channels_done_arg done;
    head.len = sizeof send_ev;
    other_ev.service = 1u;
    bench_init_view(&view, bench_fake_image_url, "Concert tonight");
    bench_set_user_id(&view, bench_fake_user_id);
    bench_load_pc(&pc_state, &view);
    memset(&host, 0, sizeof host);
    host.content = &pc_state;
    CHECK(test, bench_host_run_handler(&host, &instagram_module, &head, &other_ev));
    CHECK_EQ_U64(test, host.count, 0);
    CHECK(test, bench_host_run_handler(&host, &instagram_module, &head, &send_ev));
    CHECK_EQ_U64(test, host.count, 1);
    CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !ig_bench_contains(host.items[0].bytes, host.items[0].len, bench_fake_token));
    CHECK(test, ig_bench_contains(host.items[0].bytes, host.items[0].len, bench_fake_user_id));
    CHECK(test, bench_host_run_handler(&host, &instagram_module, &head, &edit_ev));
    CHECK_EQ_U64(test, host.count, 1);
    CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, host.items[0].bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, done.error_code, 1);
}

static void t_parse_module_emits_refusal_text_before_result(ctest_t *test) {
    outcall_go go_ev = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 15, 1769889600);
    static const char body[] = "{\"error\":{\"message\":\"Bad\\nimage url\",\"code\":100}}";
    outcall_answered ans = bench_make_answered(15, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 16, 1769889601);
    channels_refusal_text ref;
    outcall_result res;
    memset(&state, 0, sizeof state);
    bench_host_fold(&instagram_2_module, &state, &go_head, &go_ev);
    memset(&host, 0, sizeof host);
    host.calls = &state.calls;
    host.tail = core_str_from_cstr(body);
    ans.body_bytes = (uint32_t)host.tail.len;
    ans_head.len = sizeof ans;
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 2);
    CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_REFUSAL_TEXT);
    memcpy(&ref, host.items[0].bytes, sizeof ref);
    CHECK_EQ_U64(test, ref.http_status, 400);
    CHECK_EQ_U64(test, ref.channel, 5);
    CHECK_EQ_MEM(test, host.items[0].bytes + sizeof ref, ref.text_bytes, "Bad image url", 13);
    CHECK_EQ_U64(test, host.items[1].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, host.items[1].bytes, sizeof res);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
}

static void t_parse_module_folds_go_handles_answer_and_ignores_dup(ctest_t *test) {
    outcall_go go_ev = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 10, 1769889600);
    static const char body[] = "{\"id\":\"ctr_77\"}";
    outcall_answered ans = bench_make_answered(10, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 11, 1769889601);
    static outcall_result res;
    channels_done_arg done;
    memset(&state, 0, sizeof state);
    bench_host_fold(&instagram_2_module, &state, &go_head, &go_ev);
    memset(&host, 0, sizeof host);
    host.calls = &state.calls;
    host.tail = core_str_from_cstr(body);
    ans.body_bytes = (uint32_t)host.tail.len;
    ans_head.len = sizeof ans;
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 1);
    CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, host.items[0].bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "ctr_77", 6);
    ev_head res_head = bench_make_head(CHANNELS_OUTCALL_RESULT, 12, 1769889601);
    res_head.len = sizeof res;
    bench_host_fold(&instagram_2_module, &state, &res_head, &res);
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 0);
}

static void t_parse_module_reads_blob_and_clears_on_start(ctest_t *test) {
    outcall_go go_ev = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_88");
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 20, 1769889600);
    ev_started started = {.starts = 2};
    ev_head start_head = bench_make_head(EV_KIND_STARTED, 21, 1769889601);
    outcall_answered ans = bench_make_answered(20, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 22, 1769889602);
    outcall_result res;
    memset(&state, 0, sizeof state);
    bench_host_fold(&instagram_2_module, &state, &go_head, &go_ev);
    memset(&host, 0, sizeof host);
    host.calls = &state.calls;
    host.blob = core_str_from_cstr("{\"id\":\"med_88\"}");
    memset(host.blob_hash, 0x33, sizeof host.blob_hash);
    ans.in_blob = 1;
    ans_head.len = sizeof ans;
    memcpy(ans.blob_hash, host.blob_hash, EV_BLOB_HASH_BYTES);
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 1);
    memcpy(&res, host.items[0].bytes, sizeof res);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
    bench_host_fold(&instagram_2_module, &state, &start_head, &started);
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 0);
}

static void t_short_scratch_refuses_cleanly(ctest_t *test) {
    outcall_go go_ev = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 9, 1769889600);
    outcall_result res;
    head.len = sizeof go_ev;
    memset(&host, 0, sizeof host);
    host.scratch_bytes = 64;
    CHECK(test, bench_host_run_handler(&host, &instagram_module, &head, &go_ev));
    CHECK_EQ_U64(test, host.count, 1);
    memcpy(&res, host.items[0].bytes, sizeof res);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_TOO_LARGE);
}

static chan_sends_state sends_state;

static const chan_sends_state *ig_sends(void) {
    static const uint8_t pub_id[CHANNELS_ID_BYTES] = {0xAAu};
    memset(&sends_state, 0, sizeof sends_state);
    chan_sends_kit_from(&sends_state, pub_id, 1769889600);
    return &sends_state;
}

static uint8_t run_ig_check(ctest_t *test, const char *body, uint8_t approved) {
    outcall_go go_ev = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 30, 1769889600);
    outcall_answered ans = bench_make_answered(30, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 31, 1769889601);
    outcall_result res;
    channels_done_arg done;
    memset(&state, 0, sizeof state);
    bench_host_fold(&instagram_2_module, &state, &go_head, &go_ev);
    bench_init_view(&view, bench_fake_image_url, "Concert tonight");
    view.approved = approved;
    bench_load_pc(&pc_state, &view);
    memset(&host, 0, sizeof host);
    host.content = &pc_state;
    host.sends = ig_sends();
    host.calls = &state.calls;
    host.tail = core_str_from_cstr(body);
    ans.body_bytes = (uint32_t)host.tail.len;
    ans_head.len = sizeof ans;
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 1);
    memcpy(&res, host.items[0].bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    return done.check_verdict;
}

static void t_parse_module_check_uses_approved_caption_target(ctest_t *test) {
    static const char match_body[] =
        "{\"data\":[{\"id\":\"med_1\",\"caption\":\"Concert tonight\",\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    static const char other_body[] =
        "{\"data\":[{\"id\":\"med_2\",\"caption\":\"Different post\",\"timestamp\":\"2026-01-31T20:05:00+0000\"}]}";
    CHECK_EQ_U64(test, run_ig_check(test, match_body, 1u), 1);
    CHECK_EQ_U64(test, run_ig_check(test, other_body, 1u), 2);
    CHECK_EQ_U64(test, run_ig_check(test, match_body, 0u), 3);
}

static void t_instagram_module_check_permalink_emits_address(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"med_9\",\"caption\":\"Concert tonight\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\",\"permalink\":\"https://example.invalid/p/9\"}]}";
    outcall_go go_ev = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 40, 1769889600);
    outcall_answered ans = bench_make_answered(40, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 41, 1769889601);
    channels_address address;
    outcall_result res;
    memset(&state, 0, sizeof state);
    bench_host_fold(&instagram_2_module, &state, &go_head, &go_ev);
    bench_init_view(&view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&pc_state, &view);
    memset(&host, 0, sizeof host);
    host.content = &pc_state;
    host.sends = ig_sends();
    host.calls = &state.calls; host.tail = core_str_from_cstr(body);
    ans.body_bytes = (uint32_t)host.tail.len; ans_head.len = sizeof ans;
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 2); CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_ADDRESS);
    memcpy(&address, host.items[0].bytes, sizeof address);
    CHECK_EQ_U64(test, address.pub_id[0], 0xAAu); CHECK_EQ_U64(test, address.channel, 5);
    CHECK_EQ_U64(test, address.url_bytes, 27);
    CHECK(test, ig_bench_contains(host.items[0].bytes + sizeof address, address.url_bytes,
                                  "https://example.invalid/p/9"));
    CHECK_EQ_U64(test, host.items[1].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, host.items[1].bytes, sizeof res); CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
}

static void t_instagram_module_check_drops_permalink_with_token(ctest_t *test) {
    static const char body[] =
        "{\"data\":[{\"id\":\"med_9\",\"caption\":\"Concert tonight\","
        "\"timestamp\":\"2026-01-31T20:05:00+0000\","
        "\"permalink\":\"https://example.invalid/p/9?access_token=abc\"}]}";
    outcall_go go_ev = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    ev_head go_head = bench_make_head(CHANNELS_OUTCALL_GO, 50, 1769889600);
    outcall_answered ans = bench_make_answered(50, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    ev_head ans_head = bench_make_head(CHANNELS_OUTCALL_ANSWERED, 51, 1769889601);
    outcall_result res;
    memset(&state, 0, sizeof state);
    bench_host_fold(&instagram_2_module, &state, &go_head, &go_ev);
    bench_init_view(&view, bench_fake_image_url, "Concert tonight");
    bench_load_pc(&pc_state, &view);
    memset(&host, 0, sizeof host);
    host.content = &pc_state;
    host.sends = ig_sends();
    host.calls = &state.calls;
    host.tail = core_str_from_cstr(body);
    ans.body_bytes = (uint32_t)host.tail.len;
    ans_head.len = sizeof ans;
    CHECK(test, bench_host_run_handler(&host, &instagram_2_module, &ans_head, &ans));
    CHECK_EQ_U64(test, host.count, 1);
    CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, host.items[0].bytes, sizeof res);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
}

static void ig_story_refusal_no_request(ctest_t *test, uint8_t images, uint32_t expected_code) {
    outcall_go send_ev = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 6, 1769889600);
    outcall_result res;
    channels_done_arg done;
    head.len = sizeof send_ev;
    if (images == 0u) bench_init_view(&view, NULL, "Story text");
    else if (images == 1u) bench_init_view(&view, bench_fake_image_url, "Story text");
    else bench_init_carousel_view(&view, "Story text");
    view.story = 1u;
    if (images == 2u) view.image_count = 2u;
    bench_load_pc(&pc_state, &view);
    pc_state.places.channel_story[view.channel - 1u] = 2u;
    memset(&host, 0, sizeof host);
    host.content = &pc_state;
    host.sends = ig_sends();
    CHECK(test, bench_host_run_handler(&host, &instagram_module, &head, &send_ev));
    CHECK_EQ_U64(test, host.count, 1);
    CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, host.items[0].bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    CHECK_EQ_U64(test, done.error_code, expected_code);
}

static void t_module_refuses_an_unusable_user_for_every_call(ctest_t *test) {
    static const char *const bad[] = {"..", "17/1", "17?a=b", "17%2e", "17 1"};
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_PUBLISH_STEP, CHANNELS_OP_CHECK};
    ev_head head = bench_make_head(CHANNELS_OUTCALL_GO, 5, 1769889600);
    outcall_result res;
    channels_done_arg done;
    for (size_t index = 0; index < 15u; index++) {
        uint16_t operation = operations[index % 3u];
        bool publishes = operation == CHANNELS_OP_PUBLISH_STEP;
        uint8_t step = operation == CHANNELS_OP_SEND ? CHANNELS_STEP_CONTAINER : CHANNELS_STEP_SINGLE;
        outcall_go event = bench_make_go(operation, publishes ? CHANNELS_STEP_PUBLISH : step, publishes ? "ctr_1" : NULL);
        head.len = sizeof event;
        bench_init_view(&view, bench_fake_image_url, "Concert tonight");
        bench_set_user_id(&view, bad[index % 5u]);
        bench_load_pc(&pc_state, &view);
        memset(&host, 0, sizeof host);
        host.content = &pc_state;
        CHECK(test, bench_host_run_handler(&host, &instagram_module, &head, &event));
        CHECK_EQ_U64(test, host.items[0].kind, CHANNELS_OUTCALL_RESULT);
        memcpy(&res, host.items[0].bytes, sizeof res);
        memcpy(&done, res.done_arg, sizeof done);
        CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, done.error_code, CHANNELS_REFUSE_BAD_ROUTE);
    }
}

static void t_story_refused_locally_before_request(ctest_t *test) {
    ig_story_refusal_no_request(test, 0u, 5u);
    ig_story_refusal_no_request(test, 2u, 6u);
}

CTEST_SUITE("instagram_module",
            {"request_module_emits_request_and_refuses_edit", t_request_module_emits_request_and_refuses_edit},
            {"parse_module_emits_refusal_text_before_result", t_parse_module_emits_refusal_text_before_result},
            {"parse_module_folds_go_handles_answer_and_ignores_dup",
             t_parse_module_folds_go_handles_answer_and_ignores_dup},
            {"parse_module_reads_blob_and_clears_on_start", t_parse_module_reads_blob_and_clears_on_start},
            {"short_scratch_refuses_cleanly", t_short_scratch_refuses_cleanly},
            {"parse_module_check_uses_approved_caption_target",
             t_parse_module_check_uses_approved_caption_target},
            {"parse_module_check_permalink_emits_address_before_result",
             t_instagram_module_check_permalink_emits_address},
            {"parse_module_check_drops_permalink_with_token_query",
             t_instagram_module_check_drops_permalink_with_token},
            {"module_refuses_an_unusable_user_for_every_call", t_module_refuses_an_unusable_user_for_every_call},
            {"story_refused_locally_before_request", t_story_refused_locally_before_request})
