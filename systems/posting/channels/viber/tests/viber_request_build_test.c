#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static posting_content_view view_slot;
static viber_capture_out cap_slot;
static void check_refused_err(ctest_t *test, uint16_t operation, uint32_t expected_err) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_view(&view_slot, 13, 1, "Hello");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 13, 2, operation);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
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

static void t_send_text_refuses_until_custom_header_exists(ctest_t *test) {
    check_refused_err(test, 1, 1);
}

static void t_send_picture_refuses_until_custom_header_exists(ctest_t *test) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_view(&view_slot, 11, 1, "Poster caption");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-02=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/poster.jpg");
    viber_bench_init_go(&req, 11, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, res.http_status, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, 1);
}

static void t_member_id_fallback_refuses_without_sending(ctest_t *test) {
    outcall_go req;
    channels_call_arg arg;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_view(&view_slot, 12, 1, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_init_go(&req, 12, 2, 1);
    memcpy(&arg, req.arg, sizeof arg);
    arg.ref_bytes = 12;
    memcpy(arg.ref, "route-ref-01", 12);
    memcpy(req.arg, &arg, sizeof arg);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, 1);
}

static void t_unsupported_operations_are_refused_before_call(ctest_t *test) {
    check_refused_err(test, 2, 1);
    check_refused_err(test, 3, 1);
    check_refused_err(test, 4, 1);
    check_refused_err(test, 5, 1);
    check_refused_err(test, 6, 1);
    check_refused_err(test, 0, 1);
    check_refused_err(test, 7, 1);
}

static void t_wrong_service_is_ignored_on_handler(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 14, 1, "Hello");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 14, 1, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 0);
}

static void t_send_picture_empty_caption_refuses_without_sending(ctest_t *test) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_view(&view_slot, 15, 1, "");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/img.jpg");
    viber_bench_init_go(&req, 15, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, 1);
}

CTEST_SUITE("viber_request_build",
            {"send_text_refuses_until_custom_header_exists", t_send_text_refuses_until_custom_header_exists},
            {"send_picture_refuses_until_custom_header_exists", t_send_picture_refuses_until_custom_header_exists},
            {"member_id_fallback_refuses_without_sending", t_member_id_fallback_refuses_without_sending},
            {"unsupported_operations_are_refused_before_call", t_unsupported_operations_are_refused_before_call},
            {"wrong_service_is_ignored_on_handler", t_wrong_service_is_ignored_on_handler},
            {"send_picture_empty_caption_refuses_without_sending",
             t_send_picture_empty_caption_refuses_without_sending})
