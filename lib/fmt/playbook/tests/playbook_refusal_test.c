#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/playbook/tests/playbook_fixture.h"

static playbook_t book_out;
static char buf_room[2048];

static void expect_err(ctest_t *test, core_str_t input, playbook_error_t want) {
    playbook_error_t err = {PLAYBOOK_OK, 999, 999};
    book_out.host_count = 7;
    CHECK_EQ_U64(test, playbook_parse(input, &book_out, &err), want.reason);
    CHECK_EQ_U64(test, err.reason, want.reason);
    CHECK_EQ_U64(test, err.line, want.line);
    CHECK_EQ_U64(test, err.column, want.column);
    CHECK_EQ_U64(test, book_out.host_count, 0);
}

static void expect_buf_err(ctest_t *test, const core_buf_t *buf, playbook_error_t want) {
    expect_err(test, core_buf_str(buf), want);
}

static void test_refuses_null_args(ctest_t *test) {
    playbook_error_t err = {PLAYBOOK_OK, 0, 0};
    core_str_t input = {playbook_minimal_text, playbook_minimal_len};
    CHECK_EQ_U64(test, playbook_parse(input, NULL, &err), PLAYBOOK_REFUSED_ARG);
    CHECK_EQ_U64(test, err.reason, PLAYBOOK_REFUSED_ARG);
    CHECK_EQ_U64(test, playbook_parse(input, &book_out, NULL), PLAYBOOK_REFUSED_ARG);
    CHECK_EQ_U64(test, playbook_parse((core_str_t){NULL, 4}, &book_out, &err), PLAYBOOK_REFUSED_ARG);
    CHECK_EQ_U64(test, err.reason, PLAYBOOK_REFUSED_ARG);
    CHECK_EQ_U64(test, playbook_write(NULL, NULL), PLAYBOOK_REFUSED_ARG);
}

static void test_refuses_bad_bytes_and_syntax(ctest_t *test) {
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\r\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 29});
    expect_err(test, core_str_from_cstr("playbook min_site\t1 1280 800\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 18});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 29});
    expect_err(test, core_str_from_cstr("\n"), (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 1});
    expect_err(test, core_str_from_cstr("# comment\n"), (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 1});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800 \n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 29});
    expect_err(test, core_str_from_cstr(" playbook min_site 1 1280 800\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 1});
    expect_err(test, core_str_from_cstr("playbook  min_site 1 1280 800\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 10});
    expect_err(test, core_str_from_cstr("playbook min_site 01 1280 800\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 1, 19});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\n\x7f\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 2, 1});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\n\x80\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 2, 1});
}

static void test_refuses_version_and_frame(ctest_t *test) {
    expect_err(test, core_str_from_cstr("playbook min_site 2 1280 800\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_VERSION, 1, 19});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1024 800\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_FRAME, 1, 21});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 720\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_FRAME, 1, 26});
}

static void test_refuses_bad_hosts(ctest_t *test) {
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost http://a.example\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 6});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost a.example:443\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 8});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost a.example/path\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 8});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost *.example\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 6});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost 127.0.0.1\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 6});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost A.example\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 6});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost -a.example\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 6});
    expect_err(test, core_str_from_cstr("playbook min_site 1 1280 800\nhost a..example\n"),
               (playbook_error_t){PLAYBOOK_REFUSED_HOST, 2, 8});
}

static void test_refuses_precond_and_check_kind(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond unknown_kind");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_PRECOND, 3, 9});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 10,20,100,40 none none Send");
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, "check home_screen pixel 0,0,10,10 abc");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_CHECK_KIND, 7, 19});
}

static void test_refuses_rect_hash_and_qid(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 1200,0,100,40 none none Send");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_RECT, 5, 18});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 0,0,10,10 ABCD:1 none Send");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_HASH, 5, 28});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control send_btn 0,0,10,10 none session_alive Send");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_QID, 5, 33});
}

static void test_refuses_step_closed_sets(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 open_inbox home_screen home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_STEP_KIND, 8, 8});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 type secret_note home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_FIELD, 8, 13});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 upload /etc/passwd home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_MEDIA, 8, 15});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 key Ctrl+W home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_KEY, 8, 12});
}

static void test_refuses_refs_and_duplicates(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "host site.test.example");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_DUPLICATE, 3, 6});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move missing_btn home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_REF, 8, 13});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark ghost_screen");
    playbook_put_line(&buf, "control send_btn 10,20,100,40 none none Send");
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, "check home_screen model 0,0,1280,800 session_alive");
    playbook_put_min_tail(&buf);
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_REF, 4, 10});
}

static void test_refuses_sequence_and_gate(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 2 move send_btn home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_SEQUENCE, 8, 6});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 click send_btn home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_SEQUENCE, 8, 14});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title");
    playbook_put_line(&buf, "gate 1 send_btn submit_ready");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_GATE, 11, 6});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title");
    playbook_put_line(&buf, "gate 1 send_btn submit_ready");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_GATE, 10, 8});
}

static void test_refuses_wait_budget_and_missing_sections(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 wait home_screen home_screen 30000");
    playbook_put_line(&buf, "step 2 wait home_screen home_screen 30000");
    playbook_put_line(&buf, "step 3 wait home_screen home_screen 30000");
    playbook_put_line(&buf, "step 4 wait home_screen home_screen 30000");
    playbook_put_line(&buf, "step 5 wait home_screen home_screen 30000");
    playbook_put_line(&buf, "step 6 wait home_screen home_screen 30000");
    playbook_put_line(&buf, "step 7 move send_btn home_screen 1");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_WAIT_BUDGET, 14, 34});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title");
    playbook_put_line(&buf, "gate 2 send_btn submit_ready");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 12, 1});
}

static void test_refuses_check_mismatch_and_click_target(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "check other_screen model 0,0,10,10 session_alive");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_REF, 8, 7});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "check home_screen model 0,0,10,10 screen_matches");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_DUPLICATE, 8, 19});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "screen empty_screen");
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_SYNTAX, 9, 1});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_line(&buf, "playbook min_site 1 1280 800");
    playbook_put_line(&buf, "host site.test.example");
    playbook_put_line(&buf, "precond session_alive");
    playbook_put_line(&buf, "landmark home_screen");
    playbook_put_line(&buf, "control first_btn 0,0,10,10 none none First");
    playbook_put_line(&buf, "control other_btn 20,0,10,10 none none Other");
    playbook_put_line(&buf, "screen home_screen");
    playbook_put_line(&buf, "check home_screen model 0,0,10,10 session_alive");
    playbook_put_line(&buf, "step 1 move first_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click other_btn home_screen 0");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_SEQUENCE, 10, 14});
}

static void test_refuses_preview_duplicate_and_empty_item(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title,title");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_DUPLICATE, 10, 44});
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    playbook_put_min_head(&buf);
    playbook_put_line(&buf, "step 1 move send_btn home_screen 0");
    playbook_put_line(&buf, "step 2 click send_btn home_screen 0");
    playbook_put_line(&buf, "preview 0,0,1280,800 preview_matches title,");
    expect_buf_err(test, &buf, (playbook_error_t){PLAYBOOK_REFUSED_FIELD, 10, 38});
}

CTEST_SUITE("playbook_refusal",
            {"refuses_null_args", test_refuses_null_args},
            {"refuses_bad_bytes_and_syntax", test_refuses_bad_bytes_and_syntax},
            {"refuses_version_and_frame", test_refuses_version_and_frame},
            {"refuses_bad_hosts", test_refuses_bad_hosts},
            {"refuses_precond_and_check_kind", test_refuses_precond_and_check_kind},
            {"refuses_rect_hash_and_qid", test_refuses_rect_hash_and_qid},
            {"refuses_step_closed_sets", test_refuses_step_closed_sets},
            {"refuses_refs_and_duplicates", test_refuses_refs_and_duplicates},
            {"refuses_sequence_and_gate", test_refuses_sequence_and_gate},
            {"refuses_wait_budget_and_missing_sections", test_refuses_wait_budget_and_missing_sections},
            {"refuses_check_mismatch_and_click_target", test_refuses_check_mismatch_and_click_target},
            {"refuses_preview_duplicate_and_empty_item", test_refuses_preview_duplicate_and_empty_item})
