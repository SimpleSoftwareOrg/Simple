#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t plan_out;
static char buf_room[4096];

static void deskplan_expect_err(ctest_t *test, core_str_t input, deskplan_rc want) {
    deskplan_error_t err = {DESKPLAN_OK, 999, 999};
    plan_out.host_count = 7;
    plan_out.format_ver = 99;
    plan_out.step_count = 5;
    CHECK_EQ_U64(test, deskplan_parse(input, &plan_out, &err), want);
    CHECK_EQ_U64(test, err.reason, want);
    CHECK_EQ_U64(test, plan_out.host_count, 0);
    CHECK_EQ_U64(test, plan_out.format_ver, 0);
    CHECK_EQ_U64(test, plan_out.step_count, 0);
}

static void deskplan_expect_buf_err(ctest_t *test, const core_buf_t *buf, deskplan_rc want) {
    deskplan_expect_err(test, core_buf_str(buf), want);
}

static void deskplan_expect_one_change(ctest_t *test, const char *from, const char *into, deskplan_rc want) {
    core_str_t base = {deskplan_example_text, deskplan_example_len};
    core_str_t needle = core_str_from_cstr(from);
    size_t pos = core_str_find(base, needle);
    CHECK(test, pos != CORE_NPOS);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, base.ptr, pos);
    core_buf_put_str(&buf, core_str_from_cstr(into));
    core_buf_put(&buf, base.ptr + pos + needle.len, base.len - pos - needle.len);
    deskplan_expect_buf_err(test, &buf, want);
}

static void deskplan_test_refuses_null_args_and_bad_write(ctest_t *test) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_str_t input = {deskplan_minimal_create, deskplan_minimal_create_len};
    CHECK_EQ_U64(test, deskplan_parse(input, NULL, &err), DESKPLAN_REFUSED_ARG);
    CHECK_EQ_U64(test, err.reason, DESKPLAN_REFUSED_ARG);
    CHECK_EQ_U64(test, deskplan_parse(input, &plan_out, NULL), DESKPLAN_REFUSED_ARG);
    CHECK_EQ_U64(test, deskplan_parse((core_str_t){NULL, 4}, &plan_out, &err), DESKPLAN_REFUSED_ARG);
    CHECK_EQ_U64(test, err.reason, DESKPLAN_REFUSED_ARG);
    CHECK_EQ_U64(test, deskplan_write(NULL, NULL), DESKPLAN_REFUSED_ARG);
    memset(&plan_out, 0, sizeof plan_out);
    core_buf_t out;
    CHECK(test, core_buf_init(&out, buf_room, sizeof buf_room));
    CHECK_EQ_U64(test, deskplan_write(&plan_out, &out), DESKPLAN_REFUSED_ARG);
}

static void deskplan_test_refuses_line_syntax_and_numbers(ctest_t *test) {
    deskplan_expect_err(test, (core_str_t){deskplan_minimal_create, deskplan_minimal_create_len - 1u},
                        DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create 2\r\n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create  2\n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create\t2\n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create 2\n\n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create 2 \n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "deskplan ", " deskplan ", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create 02\n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "create 2\n", "create +2\n", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "open form 8000", "open form 08000", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "open form 8000", "open form +8000", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "open form 8000", "open form -1", DESKPLAN_REFUSED_SYNTAX);
    deskplan_expect_one_change(test, "control title entry \"Title\"", "control title entry Title", DESKPLAN_REFUSED_SYNTAX);
}

static void deskplan_test_refuses_order_version_and_job(ctest_t *test) {
    deskplan_expect_one_change(test, "create 2", "create 1", DESKPLAN_REFUSED_VERSION);
    deskplan_expect_one_change(test, "create 2", "publish 2", DESKPLAN_REFUSED_JOB);
    deskplan_expect_one_change(test,
                               "host *.media.test.example\nframe_host \"player.test.example\"\nstart https://form.test.example/new\n",
                               "start https://form.test.example/new\nhost *.media.test.example\nframe_host \"player.test.example\"\n",
                               DESKPLAN_REFUSED_ORDER);
    deskplan_expect_one_change(test, "readback live title\n", "", DESKPLAN_REFUSED_ORDER);
    deskplan_expect_one_change(test, "step scroll title\ncompare title title\ngate publish form 15000\n",
                               "compare title title\ngate publish form 15000\nstep scroll title\n",
                               DESKPLAN_REFUSED_ORDER);
    deskplan_expect_one_change(test, "deskplan local_form create 2\n", "", DESKPLAN_REFUSED_ORDER);
    deskplan_expect_one_change(test, "signed_in text \"Signed in as test_club\"\n", "", DESKPLAN_REFUSED_ORDER);
}

static void deskplan_test_refuses_bad_hosts_and_wildcard(ctest_t *test) {
    deskplan_expect_one_change(test, "host *.media.test.example", "host *.example", DESKPLAN_REFUSED_WILDCARD);
    deskplan_expect_one_change(test, "host *.media.test.example", "host *.", DESKPLAN_REFUSED_WILDCARD);
    deskplan_expect_one_change(test, "host *.media.test.example", "host Media.test.example", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host media.test.example.", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host media.test.example:443", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host user@media.test.example", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host 127.0.0.1", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host a.*.test.example", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host -bad.test.example", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host bad..test.example", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "host *.media.test.example", "host form.test.example", DESKPLAN_REFUSED_DUPLICATE);
}

static void deskplan_test_refuses_bad_start_urls(ctest_t *test) {
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start HTTPS://form.test.example/new", DESKPLAN_REFUSED_SCHEME);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start ftp://form.test.example/new", DESKPLAN_REFUSED_SCHEME);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start http://form.example/new", DESKPLAN_REFUSED_SCHEME);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start http://test.example/new", DESKPLAN_REFUSED_SCHEME);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start http://form.not-test.example/new", DESKPLAN_REFUSED_SCHEME);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://other.test.example/new", DESKPLAN_REFUSED_URL_HOST);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://cdn.media.test.example/new", DESKPLAN_REFUSED_URL_HOST);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://a.b.media.test.example/new", DESKPLAN_REFUSED_URL_HOST);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://form.test.example:443/new", DESKPLAN_REFUSED_URL);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://user@form.test.example/new", DESKPLAN_REFUSED_URL);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://form.test.example", DESKPLAN_REFUSED_URL);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://form.test.example/new#top", DESKPLAN_REFUSED_URL);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://Form.test.example/new", DESKPLAN_REFUSED_HOST);
    deskplan_expect_one_change(test, "start https://form.test.example/new",
                               "start https://form.test.example./new", DESKPLAN_REFUSED_HOST);
}

static void deskplan_test_refuses_hostile_quoted_text_utf8(ctest_t *test) {
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\x01tle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\ttle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\x7Ftle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\"tle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\" Title\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Title \"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"A  B\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xFF\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\x80\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xD0\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xC0\xAF\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xE0\x80\xAF\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xF0\x80\x80\xAF\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xED\xA0\x80\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"\xF4\x90\x80\x80\"", DESKPLAN_REFUSED_TEXT);
}

static void deskplan_test_refuses_bidi_zw_and_embedded_nul(ctest_t *test) {
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x80\x8Ftle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x80\xAEtle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x81\xA7tle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xD8\x9Ctle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x80\x8Btle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x80\x8Ctle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x80\x8Dtle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xEF\xBB\xBFtle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE2\x81\xA0tle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xC2\xADtle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xC2\xA0tle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xE3\x80\x80tle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xCD\x8Ftle\"", DESKPLAN_REFUSED_TEXT);
    deskplan_expect_one_change(test, "\"Title\"", "\"Ti\xEF\xB8\x8Ftle\"", DESKPLAN_REFUSED_TEXT);
    core_str_t base = {deskplan_minimal_create, deskplan_minimal_create_len};
    size_t pos = core_str_find(base, core_str_from_cstr("\"Send\""));
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, base.ptr, pos + 2u);
    core_buf_put_char(&buf, '\0');
    core_buf_put(&buf, base.ptr + pos + 2u, base.len - pos - 2u);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_TEXT);
}

static void deskplan_test_refuses_path_control_step_and_sets(ctest_t *test) {
    deskplan_expect_one_change(test, "screen live /event/", "screen live event/", DESKPLAN_REFUSED_PATH);
    deskplan_expect_one_change(test, "screen live /event/", "screen live /event/#a", DESKPLAN_REFUSED_PATH);
    deskplan_expect_one_change(test, "signed_in text ", "signed_in link ", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_expect_one_change(test, "control publish button ", "control publish entry ", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_expect_one_change(test, "control kind combo ", "control kind entry ", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_expect_one_change(test, "control title entry ", "control title button ", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_expect_one_change(test, "step scroll title", "step move title", DESKPLAN_REFUSED_STEP_KIND);
    deskplan_expect_one_change(test, "step type title title", "step type title secret_note", DESKPLAN_REFUSED_FIELD);
    deskplan_expect_one_change(test, "step upload picture image_1 ", "step upload picture image_5 ", DESKPLAN_REFUSED_MEDIA);
    deskplan_expect_one_change(test, "step scroll title", "step key Ctrl+W", DESKPLAN_REFUSED_KEY);
    deskplan_expect_one_change(test, "step scroll title", "step check publish", DESKPLAN_REFUSED_CONTROL_KIND);
}

static void deskplan_test_refuses_refs_duplicates_and_unused(ctest_t *test) {
    deskplan_expect_one_change(test, "step open form 8000", "step open ghost 8000", DESKPLAN_REFUSED_REF);
    deskplan_expect_one_change(test, "step scroll title", "step scroll ghost", DESKPLAN_REFUSED_REF);
    deskplan_expect_one_change(test, "screen form /new title kind agree publish",
                               "screen form /new title kind agree publish title", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_expect_one_change(test, "control publish button \"Publish\"\n",
                               "control publish button \"Publish\"\ncontrol publish button \"Again\"\n",
                               DESKPLAN_REFUSED_DUPLICATE);
    deskplan_expect_one_change(test, "screen live /event/\n",
                               "screen live /event/\nscreen live /other/\n", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_expect_one_change(test, "compare title title\n",
                               "compare title title\ncompare title title\n", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_expect_one_change(test, "readback live title\n",
                               "readback live title\nreadback live title\n", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_expect_one_change(test, "control publish button \"Publish\"\n",
                               "control publish button \"Publish\"\ncontrol extra button \"Extra\"\n",
                               DESKPLAN_REFUSED_UNUSED);
    deskplan_expect_one_change(test, "screen live /event/\n",
                               "screen live /event/\nscreen extra /extra/\n", DESKPLAN_REFUSED_UNUSED);
}

static void deskplan_test_refuses_gate_and_enter_after_type(ctest_t *test) {
    deskplan_expect_one_change(test, "step scroll title", "step click publish", DESKPLAN_REFUSED_GATE);
    deskplan_expect_one_change(test, "step scroll title", "step scroll publish", DESKPLAN_REFUSED_GATE);
    deskplan_expect_one_change(test, "step upload picture image_1 \"image_1.png\"",
                               "step upload publish image_1 \"image_1.png\"", DESKPLAN_REFUSED_GATE);
    deskplan_expect_one_change(test, "step scroll title", "step key Enter", DESKPLAN_REFUSED_KEY);
    deskplan_expect_one_change(test, "gate publish form 15000\n", "", DESKPLAN_REFUSED_GATE);
    deskplan_expect_one_change(test, "gate publish form 15000\n",
                               "gate publish form 15000\ngate publish form 15000\n", DESKPLAN_REFUSED_GATE);
    deskplan_expect_one_change(test, "compare title title\n", "", DESKPLAN_REFUSED_COMPARE);
    deskplan_expect_one_change(test, "compare title title\n",
                               "compare title title\ncompare title short_text\n", DESKPLAN_REFUSED_COMPARE);
    deskplan_expect_one_change(test, "gate publish form 15000", "gate title form 15000",
                               DESKPLAN_REFUSED_CONTROL_KIND);
}

static void deskplan_test_refuses_money_and_prepare_submit_rules(ctest_t *test) {
    deskplan_expect_one_change(test, "compare title title\n",
                               "compare title title\nmoney total text \"Total\"\nmoney limit approved\n",
                               DESKPLAN_REFUSED_MONEY);
    deskplan_expect_one_change(test, "create 2", "submit 2", DESKPLAN_REFUSED_MONEY);
    core_buf_t buf;
    core_str_t prep = {deskplan_minimal_prepare, deskplan_minimal_prepare_len};
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    size_t pos = core_str_find(prep, core_str_from_cstr("money total text \"Total\"\n"));
    core_buf_put(&buf, prep.ptr, pos);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_MONEY);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    pos = core_str_find(prep, core_str_from_cstr("money limit approved\n"));
    core_buf_put(&buf, prep.ptr, pos);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_MONEY);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, prep.ptr, prep.len);
    deskplan_put_line(&buf, "gate title form 0");
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_GATE);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    size_t lim_pos = core_str_find(prep, core_str_from_cstr("approved"));
    core_buf_put(&buf, prep.ptr, lim_pos);
    deskplan_put_line(&buf, "optional");
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_MONEY);
}

static void deskplan_expect_sub_change(ctest_t *test, const char *from, const char *into, deskplan_rc want) {
    core_str_t base = {deskplan_minimal_submit, deskplan_minimal_submit_len};
    core_str_t needle = core_str_from_cstr(from);
    size_t pos = core_str_find(base, needle);
    CHECK(test, pos != CORE_NPOS);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, base.ptr, pos);
    core_buf_put_str(&buf, core_str_from_cstr(into));
    core_buf_put(&buf, base.ptr + pos + needle.len, base.len - pos - needle.len);
    deskplan_expect_buf_err(test, &buf, want);
}

static void deskplan_test_refuses_submit_and_money_variants(ctest_t *test) {
    deskplan_expect_sub_change(test, "money total text \"Total\"\n", "", DESKPLAN_REFUSED_MONEY);
    deskplan_expect_sub_change(test, "money limit approved\n", "", DESKPLAN_REFUSED_MONEY);
    deskplan_expect_sub_change(test, "gate send form 5000\n", "", DESKPLAN_REFUSED_GATE);
    deskplan_expect_sub_change(test, "money limit approved\n",
                               "money limit approved\nmoney extra text \"Extra\"\n", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_expect_sub_change(test, "money total ", "money title ", DESKPLAN_REFUSED_DUPLICATE);
}

static void deskplan_test_refuses_check_job_forbidden_steps(ctest_t *test) {
    core_buf_t buf;
    core_str_t live = {deskplan_minimal_check_live, deskplan_minimal_check_live_len};
    size_t pos = core_str_find(live, core_str_from_cstr("step scroll heading\n"));
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, live.ptr, pos);
    deskplan_put_line(&buf, "step click heading");
    core_buf_put(&buf, live.ptr + pos + 20u, live.len - pos - 20u);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_JOB_STEP);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, live.ptr, pos);
    deskplan_put_line(&buf, "step wait 100");
    core_buf_put(&buf, live.ptr + pos + 20u, live.len - pos - 20u);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_JOB_STEP);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, live.ptr, pos + 20u);
    deskplan_put_line(&buf, "compare heading title");
    core_buf_put(&buf, live.ptr + pos + 20u, live.len - pos - 20u);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_JOB_STEP);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, live.ptr, pos + 20u);
    deskplan_put_line(&buf, "gate heading live 0");
    core_buf_put(&buf, live.ptr + pos + 20u, live.len - pos - 20u);
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_GATE);
    CHECK(test, core_buf_init(&buf, buf_room, sizeof buf_room));
    core_buf_put(&buf, deskplan_minimal_check_signed, deskplan_minimal_check_signed_len);
    deskplan_put_line(&buf, "step key Enter");
    deskplan_expect_buf_err(test, &buf, DESKPLAN_REFUSED_JOB_STEP);
}

CTEST_SUITE("deskplan_refusal",
            {"refuses_null_args_and_bad_write", deskplan_test_refuses_null_args_and_bad_write},
            {"refuses_line_syntax_and_numbers", deskplan_test_refuses_line_syntax_and_numbers},
            {"refuses_order_version_and_job", deskplan_test_refuses_order_version_and_job},
            {"refuses_bad_hosts_and_wildcard", deskplan_test_refuses_bad_hosts_and_wildcard},
            {"refuses_bad_start_urls", deskplan_test_refuses_bad_start_urls},
            {"refuses_hostile_quoted_text_utf8", deskplan_test_refuses_hostile_quoted_text_utf8},
            {"refuses_bidi_zw_and_embedded_nul", deskplan_test_refuses_bidi_zw_and_embedded_nul},
            {"refuses_path_control_step_and_sets", deskplan_test_refuses_path_control_step_and_sets},
            {"refuses_refs_duplicates_and_unused", deskplan_test_refuses_refs_duplicates_and_unused},
            {"refuses_gate_and_enter_after_type", deskplan_test_refuses_gate_and_enter_after_type},
            {"refuses_money_and_prepare_submit_rules", deskplan_test_refuses_money_and_prepare_submit_rules},
            {"refuses_submit_and_money_variants", deskplan_test_refuses_submit_and_money_variants},
            {"refuses_check_job_forbidden_steps", deskplan_test_refuses_check_job_forbidden_steps})
