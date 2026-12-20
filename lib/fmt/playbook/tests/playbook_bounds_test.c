#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/playbook/tests/playbook_fixture.h"

static playbook_t book_out;
static char big_room[36000];

static playbook_rc try_parse(const core_buf_t *buf, playbook_error_t *err) {
    return playbook_parse(core_buf_str(buf), &book_out, err);
}

static void add_numbered_host(core_buf_t *buf, uint32_t idx) {
    core_buf_put_str(buf, core_str_from_cstr("host s"));
    core_buf_put_u64(buf, idx);
    core_buf_put_str(buf, core_str_from_cstr(".test.example\n"));
}

static void add_numbered_ctrl(core_buf_t *buf, uint32_t idx) {
    core_buf_put_str(buf, core_str_from_cstr("control ctrl_"));
    core_buf_put_u64(buf, idx);
    core_buf_put_str(buf, core_str_from_cstr(" 0,0,10,10 none none Btn\n"));
}

static void add_numbered_screen(core_buf_t *buf, uint32_t idx) {
    core_buf_put_str(buf, core_str_from_cstr("screen scr_"));
    core_buf_put_u64(buf, idx);
    core_buf_put_str(buf, core_str_from_cstr("\ncheck scr_"));
    core_buf_put_u64(buf, idx);
    core_buf_put_str(buf, core_str_from_cstr(" model 0,0,10,10 session_alive\n"));
}

static void test_file_size_bounds(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    memset(big_room, 'a', sizeof big_room);
    CHECK_EQ_U64(test, playbook_parse((core_str_t){"", 0}, &book_out, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 0);
    CHECK_EQ_U64(test, err.column, 0);
    CHECK_EQ_U64(test, playbook_parse((core_str_t){big_room, 32769}, &book_out, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 0);
    CHECK_EQ_U64(test, err.column, 0);
}

static void test_line_length_bounds(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    core_buf_put_str(&buf, core_str_from_cstr("control send_btn 0,0,10,10 "
        "1111111111111111111111111111111111111111111111111111111111111111:100 locate_control "));
    playbook_put_rep(&buf, 'L', 49);
    core_buf_put_char(&buf, '\n');
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, "check home_screen model 0,0,1280,800 session_alive");
    playbook_put_min_tail(&buf);
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, book_out.controls[0].crop_tol, 100);
    CHECK_EQ_U64(test, book_out.controls[0].label_len, 49);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_rep(&buf, 'x', 161);
    core_buf_put_char(&buf, '\n');
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 2);
    CHECK_EQ_U64(test, err.column, 161);
}

static void test_host_count_and_length_bounds(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    for (uint32_t idx = 0; idx < 9; idx++) {
        add_numbered_host(&buf, idx);
    }
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 10);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host a.b");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_HOST);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host a.bc");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 0,0,10,10 none none Go");
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, "check home_screen model 0,0,10,10 session_alive");
    playbook_put_min_tail(&buf);
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_OK);
}

static void test_name_and_label_bounds(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook ab 1 1280 800");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.column, 10);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    core_buf_put_str(&buf, core_str_from_cstr("playbook "));
    playbook_put_rep(&buf, 'a', 33);
    playbook_put_line(&buf, " 1 1280 800");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook abc 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    core_buf_put_str(&buf, core_str_from_cstr("control send_btn 0,0,10,10 none none "));
    playbook_put_rep(&buf, 'L', 65);
    core_buf_put_char(&buf, '\n');
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 5);
}

static void test_control_and_screen_count_bounds(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark scr_0");
    for (uint32_t idx = 0; idx < 65; idx++) {
        add_numbered_ctrl(&buf, idx);
    }
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 69);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark scr_0");
    add_numbered_ctrl(&buf, 0);
    for (uint32_t idx = 0; idx < 65; idx++) {
        add_numbered_screen(&buf, idx);
    }
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 134);
}

static void test_check_and_readback_bounds(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "check home_screen hash 0,0,10,10 "
                            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    playbook_put_line(&buf, "check home_screen crop 0,0,10,10 "
                            "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 100");
    playbook_put_line(&buf, "check home_screen model 0,0,10,10 screen_matches");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 10);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title");
    playbook_put_line(&buf, "gate 2 send_btn submit_ready");
    playbook_put_line(&buf, "readback home_screen readback_outcome 999");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 12);
}

static void test_step_wait_and_readback_count_bounds(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 wait home_screen home_screen 30001");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 8);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title");
    playbook_put_line(&buf, "gate 2 send_btn submit_ready");
    for (uint32_t idx = 0; idx < 5; idx++) {
        playbook_put_line(&buf, "readback home_screen readback_outcome 1000");
    }
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 16);
}

static void test_exact_max_steps_and_total_wait(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_min_head(&buf);
    for (uint32_t idx = 1; idx <= 62; idx++) {
        core_buf_put_str(&buf, core_str_from_cstr("step "));
        core_buf_put_u64(&buf, idx);
        playbook_put_line(&buf, " wait home_screen home_screen 0");
    }
    playbook_put_line(&buf, "step 63 move send_btn home_screen 30000");
    playbook_put_line(&buf, "step 64 click send_btn home_screen 30000");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches "
                            "title,short_text,body_text,event_date,event_time,lineup,dress_code,"
                            "ticket_note,event_url,image_1,image_2,image_3");
    playbook_put_line(&buf, "gate 64 send_btn submit_ready");
    playbook_put_line(&buf, "readback home_screen readback_outcome 30000");
    playbook_put_line(&buf, "readback home_screen readback_outcome 30000");
    playbook_put_line(&buf, "readback home_screen readback_outcome 30000");
    playbook_put_line(&buf, "readback home_screen readback_outcome 30000");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, book_out.step_count, 64);
    CHECK_EQ_U64(test, book_out.readback_count, 4);
    CHECK_EQ_U64(test, book_out.preview.field_count, 12);
    CHECK_EQ_U64(test, book_out.total_wait_ms, 180000);
}

static void test_write_overflow_and_preview_13_items(ctest_t *test) {
    core_buf_t buf;
    char tiny[16];
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches "
                            "title,short_text,body_text,event_date,event_time,lineup,dress_code,"
                            "ticket_note,event_url,image_1,image_2,image_3,image_4");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 10);
    CHECK_EQ_U64(test, playbook_parse((core_str_t){playbook_minimal_text, playbook_minimal_len}, &book_out, &err),
                 PLAYBOOK_OK);
    CHECK(test, core_buf_init(&buf, tiny, sizeof tiny));
    CHECK_EQ_U64(test, playbook_write(&book_out, &buf), PLAYBOOK_REFUSED_BOUND);
}

static void test_host_128_label_64_and_crop_tol_101(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook abcdefghijklmnopqrstuvwxyz012345 1 1280 800");
    core_buf_put_str(&buf, core_str_from_cstr("host "));
    playbook_put_rep(&buf, 'a', 63);
    core_buf_put_char(&buf, '.');
    playbook_put_rep(&buf, 'b', 56);
    playbook_put_line(&buf, ".example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    core_buf_put_str(&buf, core_str_from_cstr("control send_btn 0,0,1280,800 none none "));
    playbook_put_rep(&buf, 'L', 64);
    core_buf_put_char(&buf, '\n');
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, "check home_screen crop 1279,799,1,1 "
                            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa 0");
    playbook_put_min_tail(&buf);
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_OK);
    CHECK_EQ_U64(test, book_out.name_len, 32);
    CHECK_EQ_U64(test, book_out.hosts[0].len, 128);
    CHECK_EQ_U64(test, book_out.controls[0].label_len, 64);
    CHECK_EQ_U64(test, book_out.screens[0].checks[1].crop_tol, 0);
}

static void test_crop_tol_101_and_host_129_refused(ctest_t *test) {
    core_buf_t buf;
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    core_buf_put_str(&buf, core_str_from_cstr("host "));
    playbook_put_rep(&buf, 'a', 63);
    core_buf_put_char(&buf, '.');
    playbook_put_rep(&buf, 'b', 57);
    playbook_put_line(&buf, ".example");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_HOST);
    CHECK(test, core_buf_init(&buf, big_room, sizeof big_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 0,0,10,10 "
                            "1111111111111111111111111111111111111111111111111111111111111111:101 none Go");
    CHECK_EQ_U64(test, try_parse(&buf, &err), PLAYBOOK_REFUSED_BOUND);
    CHECK_EQ_U64(test, err.line, 5);
}

CTEST_SUITE("playbook_bounds",
            {"file_size_bounds", test_file_size_bounds},
            {"line_length_bounds", test_line_length_bounds},
            {"host_count_and_length_bounds", test_host_count_and_length_bounds},
            {"name_and_label_bounds", test_name_and_label_bounds},
            {"control_and_screen_count_bounds", test_control_and_screen_count_bounds},
            {"check_and_readback_bounds", test_check_and_readback_bounds},
            {"step_wait_and_readback_count_bounds", test_step_wait_and_readback_count_bounds},
            {"exact_max_steps_and_total_wait", test_exact_max_steps_and_total_wait},
            {"write_overflow_and_preview_13_items", test_write_overflow_and_preview_13_items},
            {"host_128_label_64_and_crop_tol_101", test_host_128_label_64_and_crop_tol_101},
            {"crop_tol_101_and_host_129_refused", test_crop_tol_101_and_host_129_refused})
