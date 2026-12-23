#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t guard_plan;
static char guard_room[4096];
static char guard_out[4096];

static core_str_t deskplan_guard_example(void) {
    return (core_str_t){deskplan_example_text, deskplan_example_len};
}

static core_str_t deskplan_guard_replace(core_str_t base, const char *from, const char *into) {
    core_str_t needle = core_str_from_cstr(from);
    size_t pos = core_str_find(base, needle);
    core_buf_t buf;
    if (pos == CORE_NPOS || !core_buf_init(&buf, guard_out, sizeof guard_out)) {
        return (core_str_t){NULL, 0};
    }
    core_buf_put(&buf, base.ptr, pos);
    core_buf_put_str(&buf, core_str_from_cstr(into));
    core_buf_put(&buf, base.ptr + pos + needle.len, base.len - pos - needle.len);
    memcpy(guard_room, guard_out, core_buf_len(&buf));
    return (core_str_t){guard_room, core_buf_len(&buf)};
}

static void deskplan_guard_expect(ctest_t *test, core_str_t text, deskplan_rc want, uint32_t line) {
    deskplan_error_t err = {DESKPLAN_OK, 99, 99};
    core_buf_t written;
    CHECK(test, text.len > 0);
    CHECK_EQ_U64(test, deskplan_parse(text, &guard_plan, &err), want);
    CHECK_EQ_U64(test, err.reason, want);
    CHECK_EQ_U64(test, err.line, line);
    if (want == DESKPLAN_OK) {
        CHECK(test, core_buf_init(&written, guard_out, sizeof guard_out));
        CHECK_EQ_U64(test, deskplan_write(&guard_plan, &written), DESKPLAN_OK);
        CHECK_EQ_MEM(test, core_buf_str(&written).ptr, core_buf_len(&written), text.ptr, text.len);
    }
}

static void deskplan_guard_change(ctest_t *test, const char *from, const char *into, deskplan_rc want) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_str_t text = deskplan_guard_replace(deskplan_guard_example(), from, into);
    CHECK(test, text.len > 0);
    CHECK_EQ_U64(test, deskplan_parse(text, &guard_plan, &err), want);
}

static void deskplan_test_start_counts_as_first_open(ctest_t *test) {
    core_str_t base = {deskplan_minimal_create, deskplan_minimal_create_len};
    core_str_t text = deskplan_guard_replace(base, "step open home 0", "step wait 0");
    deskplan_guard_expect(test, text, DESKPLAN_OK, 0);
    text = deskplan_guard_replace(text, "example/new\n", "example/account\n");
    deskplan_guard_expect(test, text, DESKPLAN_REFUSED_GATE, 10);
    text = deskplan_guard_replace(text, "example/account\n", "example/new/confirm\n");
    deskplan_guard_expect(test, text, DESKPLAN_REFUSED_GATE, 10);
    text = deskplan_guard_replace(text, "screen home /new ", "screen home /new/ ");
    deskplan_guard_expect(test, text, DESKPLAN_OK, 0);
    text = deskplan_guard_replace(text, "step wait 0", "step open home 0");
    text = deskplan_guard_replace(text, "example/new/confirm\n", "example/account\n");
    deskplan_guard_expect(test, text, DESKPLAN_OK, 0);
}

static void deskplan_test_select_never_picks_gate_or_forbidden(ctest_t *test) {
    deskplan_guard_change(test, "\"Party\"", "\"Concert\"", DESKPLAN_OK);
    deskplan_guard_change(test, "\"Party\"", "\"PUBLISH\"", DESKPLAN_REFUSED_GATE);
    deskplan_guard_change(test, "\"Party\"", "\"delete\"", DESKPLAN_REFUSED_FORBIDDEN);
}

static void deskplan_test_forbidden_name_is_on_a_visited_screen(ctest_t *test) {
    core_str_t base = {deskplan_minimal_prepare, deskplan_minimal_prepare_len};
    deskplan_guard_expect(test, base, DESKPLAN_OK, 0);
    deskplan_guard_expect(test, deskplan_guard_replace(base, "forbidden \"Pay now\"", "forbidden \"Pay nwo\""),
                          DESKPLAN_REFUSED_FORBIDDEN, 7);
    deskplan_guard_expect(test, deskplan_guard_replace(base, "pay button ", "pay text "), DESKPLAN_REFUSED_FORBIDDEN, 7);
    deskplan_guard_expect(test, deskplan_guard_replace(base, "/pay title pay", "/pay title"), DESKPLAN_REFUSED_FORBIDDEN, 7);
    deskplan_guard_expect(test, deskplan_guard_replace(base, "step type", "step click pay\nstep type"),
                          DESKPLAN_REFUSED_FORBIDDEN, 15);
    core_str_t text = deskplan_guard_replace(deskplan_guard_example(), " publish remove\n", " publish\n");
    text = deskplan_guard_replace(text, "screen live /event/", "screen live /event/ remove");
    deskplan_guard_expect(test, text, DESKPLAN_REFUSED_FORBIDDEN, 13);
}

static void deskplan_test_imitated_letters_refused(ctest_t *test) {
    deskplan_guard_change(test, "button \"Picture\"", "button \"\xCE\xA1ublish\"", DESKPLAN_REFUSED_TEXT);
    deskplan_guard_change(test, "button \"Picture\"", "button \"\xEF\xBC\xB0ublish\"", DESKPLAN_REFUSED_TEXT);
    deskplan_guard_change(test, "button \"Picture\"", "button \"Publ\xC4\xB1sh\"", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_guard_change(test, "button \"Picture\"", "button \"\xC5\xBB\xC3\x93\xC5\x81W\"", DESKPLAN_OK);
}

static void deskplan_test_frame_hosts_roundtrip(ctest_t *test) {
    deskplan_guard_expect(test, deskplan_guard_example(), DESKPLAN_OK, 0);
    core_str_t text = deskplan_guard_replace(deskplan_guard_example(), "frame_host \"player.test.example\"\n",
                                             "frame_host \"f1.example\"\nframe_host \"f2.example\"\nframe_host \"f3.example\"\n"
                                             "frame_host \"f4.example\"\nframe_host \"f5.example\"\nframe_host \"f6.example\"\n"
                                             "frame_host \"f7.example\"\nframe_host \"form.test.example\"\n");
    deskplan_guard_expect(test, text, DESKPLAN_OK, 0);
    CHECK_EQ_U64(test, guard_plan.frame_host_count, 8);
    CHECK_EQ_STR(test, guard_plan.frame_hosts[0].pattern, "f1.example");
    CHECK_EQ_STR(test, guard_plan.frame_hosts[7].pattern, "form.test.example");
    text = deskplan_guard_replace(text, "frame_host \"f7.example\"\n", "frame_host \"f7.example\"\nframe_host \"f8.example\"\n");
    deskplan_guard_expect(test, text, DESKPLAN_REFUSED_BOUND, 12);
    text = deskplan_guard_replace(deskplan_guard_example(), "frame_host \"player.test.example\"\n", "");
    deskplan_guard_expect(test, text, DESKPLAN_OK, 0);
    CHECK_EQ_U64(test, guard_plan.frame_host_count, 0);
}

static void deskplan_test_frame_hosts_refused(ctest_t *test) {
    static const char *const bad[8] = {
        "\"*.test.example\"", "\"localhost\"", "\"127.0.0.1\"", "\"Player.test.example\"",
        "\"player.test.example:443\"", "\"player.test.example/x\"", "\"\"", "\"player.test.example.\"",
    };
    for (size_t idx = 0; idx < 8u; idx++) {
        deskplan_guard_change(test, "\"player.test.example\"", bad[idx], DESKPLAN_REFUSED_HOST);
    }
    deskplan_guard_change(test, "\"player.test.example\"", "player.test.example", DESKPLAN_REFUSED_SYNTAX);
    deskplan_guard_change(test, "frame_host \"player.test.example\"\n",
                          "frame_host \"player.test.example\"\nframe_host \"player.test.example\"\n", DESKPLAN_REFUSED_DUPLICATE);
    deskplan_guard_change(test, "host *.media.test.example\nframe_host \"player.test.example\"\n",
                          "frame_host \"player.test.example\"\nhost *.media.test.example\n", DESKPLAN_REFUSED_ORDER);
    deskplan_guard_expect(test, deskplan_guard_replace(deskplan_guard_example(), "host form.test.example\n",
                                                       "frame_host \"a.example\"\nhost form.test.example\n"),
                          DESKPLAN_REFUSED_ORDER, 2);
    deskplan_guard_change(test, "signed_in text", "frame_host \"a.example\"\nsigned_in text", DESKPLAN_REFUSED_ORDER);
}

static void deskplan_test_write_refuses_bad_counts(ctest_t *test) {
    core_buf_t out;
    deskplan_guard_expect(test, deskplan_guard_example(), DESKPLAN_OK, 0);
    CHECK(test, core_buf_init(&out, guard_out, sizeof guard_out));
    for (size_t idx = 1; idx < 8u; idx++) {
        guard_plan.frame_hosts[idx] = guard_plan.frame_hosts[0];
        guard_plan.forbidden[idx] = guard_plan.forbidden[0];
    }
    guard_plan.frame_host_count = 9;
    CHECK_EQ_U64(test, deskplan_write(&guard_plan, &out), DESKPLAN_REFUSED_ARG);
    guard_plan.frame_host_count = 1;
    guard_plan.forbidden_count = 9;
    CHECK_EQ_U64(test, deskplan_write(&guard_plan, &out), DESKPLAN_REFUSED_ARG);
    guard_plan.forbidden_count = 1;
    guard_plan.frame_hosts[0].len = 129;
    CHECK_EQ_U64(test, deskplan_write(&guard_plan, &out), DESKPLAN_REFUSED_ARG);
}

CTEST_SUITE("deskplan_guard",
            {"start_counts_as_first_open", deskplan_test_start_counts_as_first_open},
            {"select_never_picks_gate_or_forbidden", deskplan_test_select_never_picks_gate_or_forbidden},
            {"forbidden_name_is_on_a_visited_screen", deskplan_test_forbidden_name_is_on_a_visited_screen},
            {"imitated_letters_refused", deskplan_test_imitated_letters_refused},
            {"frame_hosts_roundtrip", deskplan_test_frame_hosts_roundtrip},
            {"frame_hosts_refused", deskplan_test_frame_hosts_refused},
            {"write_refuses_bad_counts", deskplan_test_write_refuses_bad_counts})
