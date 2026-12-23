#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t plan_out;
static char big_room[36000];

static const char *const deskplan_bound_fields[9] = {
    "title", "short_text", "body_text", "event_date", "event_time",
    "lineup", "dress_code", "ticket_note", "event_url",
};

static deskplan_rc deskplan_try_parse(const core_buf_t *buf, deskplan_error_t *err) {
    return deskplan_parse(core_buf_str(buf), &plan_out, err);
}

static void deskplan_add_host(core_buf_t *buf, uint32_t idx) {
    core_buf_put_str(buf, core_str_from_cstr("host h"));
    core_buf_put_u64(buf, idx);
    deskplan_put_line(buf, ".test.example");
}

static void deskplan_add_ctrl(core_buf_t *buf, uint32_t idx) {
    core_buf_put_str(buf, core_str_from_cstr("control ctl_"));
    core_buf_put_u64(buf, idx);
    deskplan_put_line(buf, " entry \"Ctl\"");
}

static void deskplan_add_screen(core_buf_t *buf, uint32_t idx) {
    core_buf_put_str(buf, core_str_from_cstr("screen scr_"));
    core_buf_put_u64(buf, idx);
    core_buf_put_str(buf, core_str_from_cstr(" /s"));
    core_buf_put_u64(buf, idx);
    core_buf_put_char(buf, '\n');
}

static void deskplan_add_padded_screen(core_buf_t *buf, uint32_t idx, size_t path_len) {
    core_buf_put_str(buf, core_str_from_cstr("screen scr_"));
    core_buf_put_u64(buf, idx);
    core_buf_put_str(buf, core_str_from_cstr(" /"));
    deskplan_put_rep(buf, 'p', path_len - 1u);
    for (uint32_t pos = 0; pos < 63; pos++) {
        core_buf_put_str(buf, core_str_from_cstr(" control_name_padding_"));
        core_buf_put_u64(buf, pos);
    }
    deskplan_put_line(buf, " send");
}

static void deskplan_fill_max_file(core_buf_t *buf) {
    deskplan_put_line(buf, "deskplan file_max create 2");
    deskplan_put_line(buf, "host form.test.example");
    deskplan_put_line(buf, "start https://form.test.example/new");
    deskplan_put_line(buf, "signed_in text \"Ok\"");
    for (uint32_t idx = 0; idx < 63; idx++) {
        core_buf_put_str(buf, core_str_from_cstr("control control_name_padding_"));
        core_buf_put_u64(buf, idx);
        deskplan_put_line(buf, " entry \"CCCCCCCCCCCCCCCCCCCCCC\"");
    }
    deskplan_put_line(buf, "control send button \"Go\"");
    for (uint32_t idx = 0; idx < 15; idx++) {
        deskplan_add_padded_screen(buf, idx, 256);
    }
}

static void deskplan_test_file_size_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK_EQ_U64(test, deskplan_parse((core_str_t){"", 0}, &plan_out, &err), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_fill_max_file(&buf);
    size_t tail_len = (10u * 18u + 6u * 19u) + 19u + 20u;
    size_t base_last = 14u + 63u * 22u + (10u * 1u + 53u * 2u) + 6u;
    size_t need = 32768u - core_buf_len(&buf) - base_last - tail_len;
    deskplan_add_padded_screen(&buf, 15, need);
    for (uint32_t idx = 0; idx < 16; idx++) {
        core_buf_put_str(&buf, core_str_from_cstr("step open scr_"));
        core_buf_put_u64(&buf, idx);
        deskplan_put_line(&buf, " 0");
    }
    deskplan_put_line(&buf, "gate send scr_15 0");
    deskplan_put_line(&buf, "readback scr_0 send");
    CHECK_EQ_U64(test, core_buf_len(&buf), 32768);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, deskplan_parse((core_str_t){big_room, 32769}, &plan_out, &err), DESKPLAN_REFUSED_BOUND);
}

static void deskplan_test_line_length_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan line_ok create 2");
    deskplan_put_rep(&buf, 'a', 4096);
    core_buf_put_char(&buf, '\n');
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_SYNTAX);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan line_hi create 2");
    deskplan_put_rep(&buf, 'a', 4097);
    core_buf_put_char(&buf, '\n');
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 2);
    CHECK_EQ_U64(test, err.column, 4097);
}

static void deskplan_test_host_count_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan hosts_ok create 2");
    for (uint32_t idx = 0; idx < 32; idx++) {
        deskplan_add_host(&buf, idx);
    }
    deskplan_put_line(&buf, "start https://h0.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control send button \"Send\"");
    deskplan_put_line(&buf, "screen home /new send");
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_create_tail(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.host_count, 32);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan hosts_hi create 2");
    for (uint32_t idx = 0; idx < 33; idx++) {
        deskplan_add_host(&buf, idx);
    }
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 34);
}

static void deskplan_test_host_len_and_label_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan hlen_ok create 2");
    core_buf_put_str(&buf, core_str_from_cstr("host "));
    deskplan_put_rep(&buf, 'a', 63);
    core_buf_put_char(&buf, '.');
    deskplan_put_rep(&buf, 'b', 56);
    deskplan_put_line(&buf, ".example");
    deskplan_put_line(&buf, "host a.bc");
    deskplan_put_line(&buf, "start https://a.bc/x");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control send button \"Go\"");
    deskplan_put_line(&buf, "screen home /x send");
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_create_tail(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.hosts[0].len, 128);
    CHECK_EQ_U64(test, plan_out.hosts[1].len, 4);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan hlen_lo create 2");
    deskplan_put_line(&buf, "host a.b");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_HOST);
}

static void deskplan_test_host_129_and_label_64_refused(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan hlen_hi create 2");
    core_buf_put_str(&buf, core_str_from_cstr("host "));
    deskplan_put_rep(&buf, 'a', 63);
    core_buf_put_char(&buf, '.');
    deskplan_put_rep(&buf, 'b', 57);
    deskplan_put_line(&buf, ".example");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_HOST);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan lbl_hi create 2");
    core_buf_put_str(&buf, core_str_from_cstr("host "));
    deskplan_put_rep(&buf, 'a', 64);
    deskplan_put_line(&buf, ".example");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_HOST);
}

static void deskplan_put_min_header(core_buf_t *buf, const char *name) {
    core_buf_put_str(buf, core_str_from_cstr("deskplan "));
    deskplan_put_line(buf, name);
    deskplan_put_line(buf, "host form.test.example");
    deskplan_put_line(buf, "start https://form.test.example/new");
}

static void deskplan_test_name_and_text_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan ab create 2");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    core_buf_put_str(&buf, core_str_from_cstr("deskplan "));
    deskplan_put_rep(&buf, 'a', 33);
    deskplan_put_line(&buf, " create 2");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_min_header(&buf, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa create 2");
    core_buf_put_str(&buf, core_str_from_cstr("signed_in text \""));
    deskplan_put_rep(&buf, 'X', 128);
    deskplan_put_line(&buf, "\"");
    deskplan_put_line(&buf, "control abc button \"Z\"");
    deskplan_put_line(&buf, "screen home /new abc");
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_line(&buf, "gate abc home 0");
    deskplan_put_line(&buf, "readback home abc");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.name_len, 32);
    CHECK_EQ_U64(test, plan_out.signed_in.text_len, 128);
    CHECK_EQ_U64(test, plan_out.controls[0].name_len, 3);
    CHECK_EQ_U64(test, plan_out.controls[0].text_len, 1);
}

static void deskplan_test_text_0_and_129_refused(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan txt_lo create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"\"");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan txt_hi create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    core_buf_put_str(&buf, core_str_from_cstr("signed_in text \""));
    deskplan_put_rep(&buf, 'X', 129);
    deskplan_put_line(&buf, "\"");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
}

static void deskplan_fill_64_ctrls(core_buf_t *buf) {
    deskplan_put_min_header(buf, "ctrls_ok create 2");
    deskplan_put_line(buf, "signed_in text \"Ok\"");
    for (uint32_t idx = 0; idx < 63; idx++) {
        deskplan_add_ctrl(buf, idx);
    }
    deskplan_put_line(buf, "control send button \"Send\"");
    core_buf_put_str(buf, core_str_from_cstr("screen home /new"));
    for (uint32_t idx = 0; idx < 63; idx++) {
        core_buf_put_str(buf, core_str_from_cstr(" ctl_"));
        core_buf_put_u64(buf, idx);
    }
    deskplan_put_line(buf, " send");
    deskplan_put_line(buf, "step open home 0");
    deskplan_put_create_tail(buf);
}

static void deskplan_test_control_count_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_fill_64_ctrls(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.control_count, 64);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_min_header(&buf, "ctrls_hi create 2");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    for (uint32_t idx = 0; idx < 65; idx++) {
        deskplan_add_ctrl(&buf, idx);
    }
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 69);
}

static void deskplan_fill_16_screens(core_buf_t *buf) {
    deskplan_put_min_header(buf, "scr_ok create 2");
    deskplan_put_line(buf, "signed_in text \"Ok\"");
    deskplan_put_line(buf, "control send button \"Send\"");
    for (uint32_t idx = 0; idx < 15; idx++) {
        deskplan_add_screen(buf, idx);
    }
    deskplan_put_line(buf, "screen scr_15 /s15 send");
    for (uint32_t idx = 0; idx < 16; idx++) {
        core_buf_put_str(buf, core_str_from_cstr("step open scr_"));
        core_buf_put_u64(buf, idx);
        deskplan_put_line(buf, " 0");
    }
    deskplan_put_line(buf, "gate send scr_15 0");
    deskplan_put_line(buf, "readback scr_0 send");
}

static void deskplan_test_screen_count_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_fill_16_screens(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.screen_count, 16);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_min_header(&buf, "scr_hi create 2");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control send button \"Send\"");
    for (uint32_t idx = 0; idx < 17; idx++) {
        deskplan_add_screen(&buf, idx);
    }
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 22);
}

static void deskplan_test_step_count_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_create_head(&buf);
    for (uint32_t idx = 0; idx < 63; idx++) {
        deskplan_put_line(&buf, "step wait 30000");
    }
    deskplan_put_line(&buf, "step open home 30000");
    deskplan_put_line(&buf, "gate send home 30000");
    deskplan_put_line(&buf, "readback home send");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.step_count, 64);
    CHECK_EQ_U64(test, plan_out.total_wait_ms, 1950000);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_create_head(&buf);
    for (uint32_t idx = 0; idx < 65; idx++) {
        deskplan_put_line(&buf, "step wait 0");
    }
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 72);
}

static void deskplan_test_wait_over_30000_refused(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_create_head(&buf);
    deskplan_put_line(&buf, "step wait 30001");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_create_head(&buf);
    deskplan_put_line(&buf, "step open home 30001");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_create_head(&buf);
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_line(&buf, "gate send home 30001");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
}

static void deskplan_test_compare_count_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_min_header(&buf, "cmp_ok create 2");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    for (uint32_t idx = 0; idx < 8; idx++) {
        deskplan_add_ctrl(&buf, idx);
    }
    deskplan_put_line(&buf, "control send button \"Go\"");
    deskplan_put_line(&buf, "screen home /new send");
    for (uint32_t row = 0; row < 64; row++) {
        core_buf_put_str(&buf, core_str_from_cstr("step type ctl_"));
        core_buf_put_u64(&buf, row / 9u);
        core_buf_put_char(&buf, ' ');
        deskplan_put_line(&buf, deskplan_bound_fields[row % 9u]);
    }
    for (uint32_t row = 0; row < 64; row++) {
        core_buf_put_str(&buf, core_str_from_cstr("compare ctl_"));
        core_buf_put_u64(&buf, row / 9u);
        core_buf_put_char(&buf, ' ');
        deskplan_put_line(&buf, deskplan_bound_fields[row % 9u]);
    }
    deskplan_put_create_tail(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.compare_count, 64);
}

static void deskplan_test_compare_65_refused(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_min_header(&buf, "cmp_hi create 2");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    for (uint32_t idx = 0; idx < 8; idx++) {
        deskplan_add_ctrl(&buf, idx);
    }
    deskplan_put_line(&buf, "control send button \"Go\"");
    deskplan_put_line(&buf, "screen home /new send");
    deskplan_put_line(&buf, "step open home 0");
    for (uint32_t row = 0; row < 65; row++) {
        core_buf_put_str(&buf, core_str_from_cstr("compare ctl_"));
        core_buf_put_u64(&buf, row / 9u);
        core_buf_put_char(&buf, ' ');
        deskplan_put_line(&buf, deskplan_bound_fields[row % 9u]);
    }
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
}

static void deskplan_test_readback_4_and_5_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_min_header(&buf, "rb_lim create 2");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control title entry \"Title\"");
    deskplan_put_line(&buf, "control send button \"Send\"");
    deskplan_put_line(&buf, "control alt button \"Alt\"");
    deskplan_put_line(&buf, "screen home /new title send");
    deskplan_put_line(&buf, "screen sec /s2 alt");
    deskplan_put_line(&buf, "screen thr /s3");
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_line(&buf, "gate send home 0");
    deskplan_put_line(&buf, "readback home send");
    deskplan_put_line(&buf, "readback home title");
    deskplan_put_line(&buf, "readback sec alt");
    deskplan_put_line(&buf, "readback thr title");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.readback_count, 4);
    deskplan_put_line(&buf, "readback sec title");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
}

static void deskplan_test_path_and_write_overflow(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    char tiny[16];
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan path_ok create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control send button \"Go\"");
    core_buf_put_str(&buf, core_str_from_cstr("screen home /"));
    deskplan_put_rep(&buf, 'p', 255);
    deskplan_put_line(&buf, " send");
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_create_tail(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.screens[0].path_len, 256);
    CHECK(test, core_buf_init(&buf, tiny, sizeof tiny));
    CHECK_EQ_U64(test, deskplan_write(&plan_out, &buf), DESKPLAN_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan path_hi create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control send button \"Go\"");
    core_buf_put_str(&buf, core_str_from_cstr("screen home /"));
    deskplan_put_rep(&buf, 'p', 256);
    deskplan_put_line(&buf, " send");
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
}

static void deskplan_put_url_392(core_buf_t *buf) {
    deskplan_put_line(buf, "deskplan url_ok create 2");
    core_buf_put_str(buf, core_str_from_cstr("host "));
    deskplan_put_rep(buf, 'a', 63);
    core_buf_put_char(buf, '.');
    deskplan_put_rep(buf, 'b', 56);
    deskplan_put_line(buf, ".example");
    core_buf_put_str(buf, core_str_from_cstr("start https://"));
    deskplan_put_rep(buf, 'a', 63);
    core_buf_put_char(buf, '.');
    deskplan_put_rep(buf, 'b', 56);
    core_buf_put_str(buf, core_str_from_cstr(".example/"));
    deskplan_put_rep(buf, 'u', 255);
    core_buf_put_char(buf, '\n');
}

static void deskplan_test_url_392_and_393_bounds(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_url_392(&buf);
    deskplan_put_line(&buf, "signed_in text \"Ok\"");
    deskplan_put_line(&buf, "control send button \"Go\"");
    deskplan_put_line(&buf, "screen home /x send");
    deskplan_put_line(&buf, "step open home 0");
    deskplan_put_create_tail(&buf);
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, plan_out.start.path_len, 256);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    deskplan_put_line(&buf, "deskplan url_hi create 2");
    deskplan_put_line(&buf, "host form.test.example");
    core_buf_put_str(&buf, core_str_from_cstr("start https://form.test.example/"));
    deskplan_put_rep(&buf, 'u', 367);
    core_buf_put_char(&buf, '\n');
    CHECK_EQ_U64(test, deskplan_try_parse(&buf, &err), DESKPLAN_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.column, 7);
}

CTEST_SUITE("deskplan_bounds",
            {"file_size_bounds", deskplan_test_file_size_bounds},
            {"line_length_bounds", deskplan_test_line_length_bounds},
            {"host_count_bounds", deskplan_test_host_count_bounds},
            {"host_len_and_label_bounds", deskplan_test_host_len_and_label_bounds},
            {"host_129_and_label_64_refused", deskplan_test_host_129_and_label_64_refused},
            {"name_and_text_bounds", deskplan_test_name_and_text_bounds},
            {"text_0_and_129_refused", deskplan_test_text_0_and_129_refused},
            {"control_count_bounds", deskplan_test_control_count_bounds},
            {"screen_count_bounds", deskplan_test_screen_count_bounds},
            {"step_count_bounds", deskplan_test_step_count_bounds},
            {"wait_over_30000_refused", deskplan_test_wait_over_30000_refused},
            {"compare_count_bounds", deskplan_test_compare_count_bounds},
            {"compare_65_refused", deskplan_test_compare_65_refused},
            {"readback_4_and_5_bounds", deskplan_test_readback_4_and_5_bounds},
            {"path_and_write_overflow", deskplan_test_path_and_write_overflow},
            {"url_392_and_393_bounds", deskplan_test_url_392_and_393_bounds})
