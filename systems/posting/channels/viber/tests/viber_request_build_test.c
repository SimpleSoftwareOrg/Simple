#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static viber_config cfg_slot;
static viber_draft draft_slot;
static viber_capture_out cap_slot;
static char body_room[512];
static char path_room[64];

static void check_viber_envelope(ctest_t *test, const outcall_request *fixed, const viber_parts *parts) {
    core_buf_t path_buf;
    CHECK_EQ_U64(test, fixed->go_seq, 77);
    CHECK_EQ_U64(test, fixed->to_blob, 0);
    CHECK_EQ_U64(test, fixed->capture_bytes, 0);
    CHECK_EQ_MEM(test, parts->method.ptr, parts->method.len, "POST", 4);
    CHECK_EQ_MEM(test, parts->host.ptr, parts->host.len, "chatapi.viber.com", 17);
    CHECK_EQ_MEM(test, parts->content_type.ptr, parts->content_type.len, "application/json", 16);
    CHECK(test, core_buf_init(&path_buf, path_room, sizeof path_room));
    CHECK(test, viber_bench_fill_tpl(parts->path, core_str_from_cstr("fake-tok"), &path_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&path_buf), "/pa/post");
}

static void t_send_text_builds_post_json_request(ctest_t *test) {
    outcall_go req;
    outcall_request fixed;
    viber_parts parts;
    core_buf_t body_buf;
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 10, 1, "Hello event");
    viber_bench_init_go(&req, 10, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    check_viber_envelope(test, &fixed, &parts);
    CHECK(test, core_buf_init(&body_buf, body_room, sizeof body_room));
    CHECK(test, viber_bench_fill_tpl(parts.body, core_str_from_cstr("fake-tok"), &body_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&body_buf),
                 "{\"from\":\"admin-member-01=\",\"type\":\"text\",\"text\":\"Hello event\"}");
}

static void t_send_picture_builds_picture_json_request(ctest_t *test) {
    outcall_go req;
    outcall_request fixed;
    viber_parts parts;
    core_buf_t body_buf;
    viber_bench_init_config(&cfg_slot, true, "admin-member-02=");
    viber_bench_init_draft_pic(&draft_slot, 11, "Poster caption", "https://media.example.test/poster.jpg");
    viber_bench_init_go(&req, 11, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    check_viber_envelope(test, &fixed, &parts);
    CHECK(test, core_buf_init(&body_buf, body_room, sizeof body_room));
    CHECK(test, viber_bench_fill_tpl(parts.body, core_str_from_cstr("fake-tok"), &body_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&body_buf),
                 "{\"from\":\"admin-member-02=\",\"type\":\"picture\",\"text\":\"Poster caption\","
                 "\"media\":\"https://media.example.test/poster.jpg\"}");
}

static void t_member_id_falls_back_to_call_arg_ref(ctest_t *test) {
    outcall_go req;
    channels_call_arg arg;
    outcall_request fixed;
    viber_parts parts;
    core_buf_t body_buf;
    viber_bench_init_config(&cfg_slot, true, NULL);
    viber_bench_init_draft_text(&draft_slot, 12, 1, "Hi");
    viber_bench_init_go(&req, 12, 2, 1);
    memcpy(&arg, req.arg, sizeof arg);
    arg.ref_bytes = 12;
    memcpy(arg.ref, "route-ref-01", 12);
    memcpy(req.arg, &arg, sizeof arg);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK(test, core_buf_init(&body_buf, body_room, sizeof body_room));
    CHECK(test, viber_bench_fill_tpl(parts.body, core_str_from_cstr("fake-tok"), &body_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&body_buf),
                 "{\"from\":\"route-ref-01\",\"type\":\"text\",\"text\":\"Hi\"}");
}

static void check_refused_err(ctest_t *test, uint16_t operation, uint32_t expected_err) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 13, 1, "Hello");
    viber_bench_init_go(&req, 13, 2, operation);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, res.http_status, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_err);
}

static void t_unsupported_operations_are_refused_before_call(ctest_t *test) {
    check_refused_err(test, 2, 9001);
    check_refused_err(test, 3, 9001);
    check_refused_err(test, 4, 9001);
    check_refused_err(test, 5, 9001);
    check_refused_err(test, 6, 9001);
    check_refused_err(test, 0, 9003);
    check_refused_err(test, 7, 9003);
}

static void t_wrong_service_is_refused_before_call(ctest_t *test) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 14, 1, "Hello");
    viber_bench_init_go(&req, 14, 1, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, done.error_code, 9002);
}

static void t_send_picture_with_empty_caption_succeeds(ctest_t *test) {
    outcall_go req;
    outcall_request fixed;
    viber_parts parts;
    core_buf_t body_buf;
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_pic(&draft_slot, 15, "", "https://media.example.test/img.jpg");
    viber_bench_init_go(&req, 15, 2, 1);
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK(test, core_buf_init(&body_buf, body_room, sizeof body_room));
    CHECK(test, viber_bench_fill_tpl(parts.body, core_str_from_cstr("fake-tok"), &body_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&body_buf),
                 "{\"from\":\"admin-member-01=\",\"type\":\"picture\",\"text\":\"\","
                 "\"media\":\"https://media.example.test/img.jpg\"}");
}

CTEST_SUITE("viber_request_build",
            {"send_text_builds_post_json_request", t_send_text_builds_post_json_request},
            {"send_picture_builds_picture_json_request", t_send_picture_builds_picture_json_request},
            {"member_id_falls_back_to_call_arg_ref", t_member_id_falls_back_to_call_arg_ref},
            {"unsupported_operations_are_refused_before_call", t_unsupported_operations_are_refused_before_call},
            {"wrong_service_is_refused_before_call", t_wrong_service_is_refused_before_call},
            {"send_picture_with_empty_caption_succeeds", t_send_picture_with_empty_caption_succeeds})
