#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static viber_config cfg_slot;
static viber_draft draft_slot;
static viber_capture_out cap_slot;

typedef struct viber_req_case {
    const viber_config *cfg;
    const viber_draft *draft;
    const outcall_go *req;
} viber_req_case;

static void check_stored_refusal(ctest_t *test, const viber_req_case *req_case, uint32_t expected_err) {
    outcall_result res;
    channels_done_arg done;
    viber_bench_run_request(req_case->cfg, req_case->draft, req_case->req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_err);
}

static void t_missing_config_or_draft_is_refused(ctest_t *test) {
    outcall_go req;
    viber_req_case no_cfg = {NULL, &draft_slot, &req};
    viber_req_case no_draft = {&cfg_slot, NULL, &req};
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 40, 1, "Hi");
    viber_bench_init_go(&req, 40, 2, 1);
    check_stored_refusal(test, &no_cfg, 9004);
    check_stored_refusal(test, &no_draft, 9004);
}

static void t_mismatched_pub_id_or_revision_is_refused(ctest_t *test) {
    outcall_go req;
    viber_req_case req_case = {&cfg_slot, &draft_slot, &req};
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 41, 1, "Hi");
    viber_bench_init_go(&req, 42, 2, 1);
    check_stored_refusal(test, &req_case, 9005);
    viber_bench_init_draft_text(&draft_slot, 42, 2, "Hi");
    check_stored_refusal(test, &req_case, 9005);
}

static void t_invalid_or_missing_member_id_is_refused(ctest_t *test) {
    outcall_go req;
    viber_req_case req_case = {&cfg_slot, &draft_slot, &req};
    viber_bench_init_config(&cfg_slot, true, NULL);
    viber_bench_init_draft_text(&draft_slot, 43, 1, "Hi");
    viber_bench_init_go(&req, 43, 2, 1);
    check_stored_refusal(test, &req_case, 9006);
    cfg_slot.member_id_bytes = 65;
    check_stored_refusal(test, &req_case, 9006);
    viber_bench_init_config(&cfg_slot, true, "bad member");
    check_stored_refusal(test, &req_case, 9006);
}

static void t_extreme_lengths_and_budget_are_clamped_or_refused(ctest_t *test) {
    outcall_go req;
    outcall_request fixed;
    viber_parts parts;
    viber_req_case req_case = {&cfg_slot, &draft_slot, &req};
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    viber_bench_init_draft_text(&draft_slot, 44, 1, "Ok");
    viber_bench_init_go(&req, 44, 2, 1);
    draft_slot.text_bytes = 9000;
    check_stored_refusal(test, &req_case, 9008);
    draft_slot.text_bytes = 2;
    draft_slot.media_bytes = 2500;
    check_stored_refusal(test, &req_case, 9012);
    draft_slot.media_bytes = 0;
    req.budget_ms = 50000;
    viber_bench_run_request(&cfg_slot, &draft_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK_EQ_U64(test, fixed.budget_ms, 15000);
}

static void t_descriptor_service_mismatch_is_refused(ctest_t *test) {
    outcall_go req;
    viber_req_case req_case = {&cfg_slot, &draft_slot, &req};
    viber_bench_init_config(&cfg_slot, true, "admin-member-01=");
    cfg_slot.desc.service = 3;
    viber_bench_init_draft_text(&draft_slot, 45, 1, "Hi");
    viber_bench_init_go(&req, 45, 2, 1);
    check_stored_refusal(test, &req_case, 9002);
}

CTEST_SUITE("viber_request_stored",
            {"missing_config_or_draft_is_refused", t_missing_config_or_draft_is_refused},
            {"mismatched_pub_id_or_revision_is_refused", t_mismatched_pub_id_or_revision_is_refused},
            {"invalid_or_missing_member_id_is_refused", t_invalid_or_missing_member_id_is_refused},
            {"extreme_lengths_and_budget_are_clamped_or_refused", t_extreme_lengths_and_budget_are_clamped_or_refused},
            {"descriptor_service_mismatch_is_refused", t_descriptor_service_mismatch_is_refused})
