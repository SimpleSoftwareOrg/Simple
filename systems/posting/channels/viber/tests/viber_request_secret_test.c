#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static const char fake_token[] = "fake-viber-tok-9876543210-not-real";
static posting_content_view view_slot;
static viber_capture_out cap_slot;
static char auth_room[256];

static void t_auth_template_names_secret_and_fills_header(ctest_t *test) {
    outcall_go req;
    outcall_request fixed;
    viber_parts parts;
    core_buf_t auth_buf;
    viber_bench_init_view(&view_slot, 30, 1, "Event notice");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 30, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK_EQ_I64(test, cred_check(parts.auth), CRED_OK);
    CHECK(test, viber_bench_contains_bytes((const unsigned char *)parts.auth.ptr, parts.auth.len,
                                           "VIBER_AUTH_TOKEN", 16));
    CHECK(test, core_buf_init(&auth_buf, auth_room, sizeof auth_room));
    CHECK(test, viber_bench_fill_tpl(parts.auth, core_str_from_cstr(fake_token), &auth_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&auth_buf), "X-Viber-Auth-Token: fake-viber-tok-9876543210-not-real");
}

static void t_no_credential_bytes_in_any_emitted_event(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 31, 1, "Caption");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/show.jpg");
    viber_bench_init_go(&req, 31, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !viber_bench_contains_bytes(cap_slot.bytes, cap_slot.len, fake_token, strlen(fake_token)));
    viber_bench_init_go(&req, 31, 2, 2);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    CHECK(test, !viber_bench_contains_bytes(cap_slot.bytes, cap_slot.len, fake_token, strlen(fake_token)));
}

static void t_templates_pass_cred_check(ctest_t *test) {
    outcall_go req;
    outcall_request fixed;
    viber_parts parts;
    viber_bench_init_view(&view_slot, 32, 1, "Check templates");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 32, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK_EQ_I64(test, cred_check(parts.path), CRED_OK);
    CHECK_EQ_I64(test, cred_check(parts.auth), CRED_OK);
    CHECK_EQ_I64(test, cred_check(parts.body), CRED_OK);
}

CTEST_SUITE("viber_request_secret",
            {"auth_template_names_secret_and_fills_header", t_auth_template_names_secret_and_fills_header},
            {"no_credential_bytes_in_any_emitted_event", t_no_credential_bytes_in_any_emitted_event},
            {"templates_pass_cred_check", t_templates_pass_cred_check})
