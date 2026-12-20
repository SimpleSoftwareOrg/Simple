#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static const char fake_token[] = "fake-viber-tok-9876543210-not-real";
static posting_content_view view_slot;
static viber_capture_out cap_slot;

static void t_refuses_before_call_without_header_support(ctest_t *test) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_view(&view_slot, 30, 1, "Event notice");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 30, 2, 1);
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

static void t_no_credential_bytes_in_any_emitted_event(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 31, 1, "Caption");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/show.jpg");
    viber_bench_init_go(&req, 31, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    CHECK(test, !viber_bench_contains_bytes(cap_slot.bytes, cap_slot.len, fake_token, strlen(fake_token)));
    viber_bench_init_go(&req, 31, 2, 2);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    CHECK(test, !viber_bench_contains_bytes(cap_slot.bytes, cap_slot.len, fake_token, strlen(fake_token)));
}

CTEST_SUITE("viber_request_secret",
            {"refuses_before_call_without_header_support", t_refuses_before_call_without_header_support},
            {"no_credential_bytes_in_any_emitted_event", t_no_credential_bytes_in_any_emitted_event})
