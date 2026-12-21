#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static posting_content_view view_slot;
static viber_capture_out cap_slot;

static void check_stored_refusal(ctest_t *test, const posting_content_view *item, const outcall_go *req,
                                 uint32_t expected_err) {
    outcall_result res;
    channels_done_arg done;
    viber_bench_run_request(item, req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_err);
}

static void t_missing_content_is_refused(ctest_t *test) {
    outcall_go req;
    viber_bench_init_go(&req, 40, 2, 1);
    check_stored_refusal(test, NULL, &req, 2);
}

static void t_mismatched_pub_id_or_revision_or_unapproved_is_refused(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 41, 1, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 42, 2, 1);
    check_stored_refusal(test, &view_slot, &req, 2);
    viber_bench_init_view(&view_slot, 42, 2, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    check_stored_refusal(test, &view_slot, &req, 2);
    viber_bench_init_view(&view_slot, 42, 1, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    view_slot.approved = 0u;
    check_stored_refusal(test, &view_slot, &req, 2);
}

static void t_invalid_or_missing_member_id_is_refused(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 43, 1, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_init_go(&req, 43, 2, 1);
    check_stored_refusal(test, &view_slot, &req, 4);
    viber_bench_set_member(&view_slot, "bad member");
    check_stored_refusal(test, &view_slot, &req, 4);
}

static void t_extreme_budget_clamps_to_15000_in_request(ctest_t *test) {
    outcall_go req;
    outcall_request_headers fixed;
    viber_parts parts;
    viber_bench_init_view(&view_slot, 44, 1, "Ok");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 44, 2, 1);
    req.budget_ms = 50000;
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK_EQ_U64(test, fixed.budget_ms, 15000);
}

static void t_descriptor_service_mismatch_is_refused(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 45, 1, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    view_slot.desc.service = 3;
    viber_bench_init_go(&req, 45, 2, 1);
    check_stored_refusal(test, &view_slot, &req, 4);
}

CTEST_SUITE("viber_request_stored",
            {"missing_content_is_refused", t_missing_content_is_refused},
            {"mismatched_pub_id_or_revision_or_unapproved_is_refused",
             t_mismatched_pub_id_or_revision_or_unapproved_is_refused},
            {"invalid_or_missing_member_id_is_refused", t_invalid_or_missing_member_id_is_refused},
            {"extreme_budget_clamps_to_15000_in_request", t_extreme_budget_clamps_to_15000_in_request},
            {"descriptor_service_mismatch_is_refused", t_descriptor_service_mismatch_is_refused})
