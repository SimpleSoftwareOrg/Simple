#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static const char fake_token[] = "fake-viber-tok-9876543210-not-real";
static posting_content_view view_slot;
static viber_capture_out cap_slot;
static char fill_room[256];

static void secret_check_request(ctest_t *test) {
    outcall_request_headers fixed;
    viber_parts parts;
    core_buf_t filled_buf;
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    CHECK_EQ_U64(test, fixed.header_count, 1);
    CHECK_EQ_U64(test, fixed.auth_bytes, 0);
    CHECK_EQ_U64(test, fixed.header_secret[0], 1);
    CHECK(test, !viber_bench_contains_bytes(cap_slot.bytes, cap_slot.len, fake_token, strlen(fake_token)));
    CHECK(test, core_buf_init(&filled_buf, fill_room, sizeof fill_room));
    CHECK(test, viber_bench_fill_tpl(parts.header_value[0], core_str_from_cstr(fake_token), &filled_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&filled_buf), fake_token);
}

static void t_header_template_names_secret_and_fills_with_fake_token(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 30, 1, "Event notice");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 30, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    secret_check_request(test);
    viber_bench_init_view(&view_slot, 31, 1, "Caption");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/show.jpg");
    viber_bench_init_go(&req, 31, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    secret_check_request(test);
}

CTEST_SUITE("viber_request_secret",
            {"header_template_names_secret_and_fills_with_fake_token",
             t_header_template_names_secret_and_fills_with_fake_token})
