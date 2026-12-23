#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t rev_plan;
static char rev_room[4096];

static void deskplan_rev_expect(ctest_t *test, const core_buf_t *buf, deskplan_rc want) {
    deskplan_error_t err = {DESKPLAN_OK, 99, 99};
    rev_plan.step_count = 9;
    CHECK_EQ_U64(test, deskplan_parse(core_buf_str(buf), &rev_plan, &err), want);
    CHECK_EQ_U64(test, err.reason, want);
    CHECK_EQ_U64(test, rev_plan.step_count, 0);
}

static void deskplan_rev_change(ctest_t *test, const char *from, const char *into, deskplan_rc want) {
    core_str_t base = {deskplan_example_text, deskplan_example_len};
    core_str_t needle = core_str_from_cstr(from);
    size_t pos = core_str_find(base, needle);
    CHECK(test, pos != CORE_NPOS);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rev_room, sizeof rev_room));
    core_buf_put(&buf, base.ptr, pos);
    core_buf_put_str(&buf, core_str_from_cstr(into));
    core_buf_put(&buf, base.ptr + pos + needle.len, base.len - pos - needle.len);
    deskplan_rev_expect(test, &buf, want);
}

static void deskplan_test_rev_second_control_publish(ctest_t *test) {
    deskplan_rev_change(test,
                        "control publish button \"Publish\"\n",
                        "control publish button \"Publish\"\ncontrol second button \"Publish\"\n",
                        DESKPLAN_REFUSED_DUPLICATE);
}

static void deskplan_test_rev_control_publish_upper(ctest_t *test) {
    deskplan_rev_change(test,
                        "control publish button \"Publish\"\n",
                        "control publish button \"Publish\"\ncontrol second button \"PUBLISH\"\n",
                        DESKPLAN_REFUSED_DUPLICATE);
}

static void deskplan_test_rev_control_publish_cyrillic_p(ctest_t *test) {
    deskplan_rev_change(test,
                        "control publish button \"Publish\"\n",
                        "control publish button \"Publish\"\ncontrol second button \"\xD0\xA0ublish\"\n",
                        DESKPLAN_REFUSED_TEXT);
}

static void deskplan_test_rev_control_publish_combining(ctest_t *test) {
    deskplan_rev_change(test, "control publish button \"Publish\"",
                        "control publish button \"Publi\xCC\x81sh\"", DESKPLAN_REFUSED_TEXT);
}

static void deskplan_test_rev_key_enter_before_last_type(ctest_t *test) {
    deskplan_rev_change(test,
                        "step type title title\n",
                        "step key Enter\nstep type title title\n",
                        DESKPLAN_REFUSED_KEY);
}

static void deskplan_test_rev_key_enter_without_type(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rev_room, sizeof rev_room));
    deskplan_put_line(&buf, "deskplan no_type create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control send button \"Publish\"");
    deskplan_put_line(&buf, "screen form /new send");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step key Enter");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form send");
    deskplan_rev_expect(test, &buf, DESKPLAN_REFUSED_KEY);
}

static void deskplan_test_rev_key_enter_after_type(ctest_t *test) {
    deskplan_rev_change(test,
                        "step type title title\n",
                        "step type title title\nstep key Enter\n",
                        DESKPLAN_REFUSED_KEY);
}

static void deskplan_test_rev_key_space(ctest_t *test) {
    deskplan_rev_change(test, "step scroll title", "step key Space", DESKPLAN_REFUSED_KEY);
}

static void deskplan_test_rev_prepare_clicks_pay_now(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rev_room, sizeof rev_room));
    deskplan_put_line(&buf, "deskplan pay_click prepare 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/pay");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control title entry \"Title\"");
    deskplan_put_line(&buf, "control pay button \"Pay now\"");
    deskplan_put_line(&buf, "forbidden \"Pay now\"");
    deskplan_put_line(&buf, "screen form /pay title pay");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step type title title");
    deskplan_put_line(&buf, "step click pay");
    deskplan_put_line(&buf, "compare title title");
    deskplan_put_line(&buf, "money total text \"Total\"");
    deskplan_put_line(&buf, "money limit approved");
    deskplan_rev_expect(test, &buf, DESKPLAN_REFUSED_FORBIDDEN);
}

static void deskplan_test_rev_path_query_publish(ctest_t *test) {
    deskplan_rev_change(test, "screen live /event/", "screen live /event/?publish=1", DESKPLAN_REFUSED_PATH);
}

static void deskplan_test_rev_path_double_slash_other(ctest_t *test) {
    deskplan_rev_change(test, "screen live /event/", "screen live //other.example", DESKPLAN_REFUSED_PATH);
}

static void deskplan_test_rev_path_dotdot(ctest_t *test) {
    deskplan_rev_change(test, "screen live /event/", "screen live /../", DESKPLAN_REFUSED_PATH);
}

static void deskplan_test_rev_screen_root_slash(ctest_t *test) {
    deskplan_rev_change(test, "screen live /event/", "screen live /", DESKPLAN_REFUSED_PATH);
}

static void deskplan_test_rev_gate_control_on_no_screen(ctest_t *test) {
    deskplan_rev_change(test, "screen form /new title kind agree publish",
                        "screen form /new title kind agree", DESKPLAN_REFUSED_GATE);
}

static void deskplan_test_rev_host_localhost(ctest_t *test) {
    deskplan_rev_change(test, "host *.media.test.example", "host localhost", DESKPLAN_REFUSED_HOST);
}

static void deskplan_test_rev_host_hex_ip(ctest_t *test) {
    deskplan_rev_change(test, "host *.media.test.example", "host 0x7f.0x1", DESKPLAN_REFUSED_HOST);
}

static void deskplan_test_rev_host_wildcard_co_uk(ctest_t *test) {
    deskplan_rev_change(test, "host *.media.test.example", "host *.co.uk", DESKPLAN_REFUSED_WILDCARD);
}

static void deskplan_test_rev_text_u3164(ctest_t *test) {
    deskplan_rev_change(test, "\"Title\"", "\"Ti\xE3\x85\xA4tle\"", DESKPLAN_REFUSED_TEXT);
}

static void deskplan_test_rev_path_backslash(ctest_t *test) {
    deskplan_rev_change(test, "screen live /event/", "screen live /event/\\bad", DESKPLAN_REFUSED_PATH);
}

static void deskplan_test_rev_check_job_select(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rev_room, sizeof rev_room));
    deskplan_put_line(&buf, "deskplan chk_sel check_live 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/event/1");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control kind combo \"Category\"");
    deskplan_put_line(&buf, "screen live /event/ kind");
    deskplan_put_line(&buf, "step open live 0");
    deskplan_put_line(&buf, "step select kind \"Party\"");
    deskplan_put_line(&buf, "readback live kind");
    deskplan_rev_expect(test, &buf, DESKPLAN_REFUSED_JOB_STEP);
}

static void deskplan_test_rev_compare_ignores_field(ctest_t *test) {
    deskplan_rev_change(test, "compare title title", "compare title short_text", DESKPLAN_REFUSED_COMPARE);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rev_room, sizeof rev_room));
    deskplan_put_line(&buf, "deskplan cmp_miss create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control title entry \"Title\"");
    deskplan_put_line(&buf, "control send button \"Publish\"");
    deskplan_put_line(&buf, "screen form /new title send");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step type title title");
    deskplan_put_line(&buf, "step type title short_text");
    deskplan_put_line(&buf, "compare title short_text");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form title");
    deskplan_rev_expect(test, &buf, DESKPLAN_REFUSED_COMPARE);
}

CTEST_SUITE("deskplan_reviewer",
            {"rev_second_control_publish", deskplan_test_rev_second_control_publish},
            {"rev_control_publish_upper", deskplan_test_rev_control_publish_upper},
            {"rev_control_publish_cyrillic_p", deskplan_test_rev_control_publish_cyrillic_p},
            {"rev_control_publish_combining", deskplan_test_rev_control_publish_combining},
            {"rev_key_enter_before_last_type", deskplan_test_rev_key_enter_before_last_type},
            {"rev_key_enter_without_type", deskplan_test_rev_key_enter_without_type},
            {"rev_key_enter_after_type", deskplan_test_rev_key_enter_after_type},
            {"rev_key_space", deskplan_test_rev_key_space},
            {"rev_prepare_clicks_pay_now", deskplan_test_rev_prepare_clicks_pay_now},
            {"rev_path_query_publish", deskplan_test_rev_path_query_publish},
            {"rev_path_double_slash_other", deskplan_test_rev_path_double_slash_other},
            {"rev_path_dotdot", deskplan_test_rev_path_dotdot},
            {"rev_screen_root_slash", deskplan_test_rev_screen_root_slash},
            {"rev_gate_control_on_no_screen", deskplan_test_rev_gate_control_on_no_screen},
            {"rev_host_localhost", deskplan_test_rev_host_localhost},
            {"rev_host_hex_ip", deskplan_test_rev_host_hex_ip},
            {"rev_host_wildcard_co_uk", deskplan_test_rev_host_wildcard_co_uk},
            {"rev_text_u3164", deskplan_test_rev_text_u3164},
            {"rev_path_backslash", deskplan_test_rev_path_backslash},
            {"rev_check_job_select", deskplan_test_rev_check_job_select},
            {"rev_compare_ignores_field", deskplan_test_rev_compare_ignores_field})
