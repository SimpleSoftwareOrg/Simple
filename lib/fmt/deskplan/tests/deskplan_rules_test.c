#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/deskplan/tests/deskplan_fixture.h"

static deskplan_t rules_plan;
static deskplan_t rules_second;
static char rules_room[4096];
static char rules_out[4096];

static void deskplan_rules_expect(ctest_t *test, const core_buf_t *buf, deskplan_rc want) {
    deskplan_error_t err = {DESKPLAN_OK, 99, 99};
    rules_plan.control_count = 7;
    CHECK_EQ_U64(test, deskplan_parse(core_buf_str(buf), &rules_plan, &err), want);
    CHECK_EQ_U64(test, err.reason, want);
    if (want != DESKPLAN_OK) {
        CHECK_EQ_U64(test, rules_plan.control_count, 0);
    }
}

static void deskplan_rules_roundtrip(ctest_t *test, const core_buf_t *buf) {
    deskplan_error_t err = {DESKPLAN_OK, 0, 0};
    core_buf_t written;
    CHECK(test, core_buf_init(&written, rules_out, sizeof rules_out));
    CHECK_EQ_U64(test, deskplan_parse(core_buf_str(buf), &rules_plan, &err), DESKPLAN_OK);
    CHECK_EQ_U64(test, deskplan_write(&rules_plan, &written), DESKPLAN_OK);
    CHECK_EQ_MEM(test, core_buf_str(&written).ptr, core_buf_len(&written), core_buf_str(buf).ptr, core_buf_len(buf));
    CHECK_EQ_U64(test, deskplan_parse(core_buf_str(&written), &rules_second, &err), DESKPLAN_OK);
    CHECK(test, deskplan_test_equal(&rules_plan, &rules_second));
}

static void deskplan_rules_one_change(ctest_t *test, const char *from, const char *into, deskplan_rc want) {
    core_str_t base = {deskplan_example_text, deskplan_example_len};
    core_str_t needle = core_str_from_cstr(from);
    size_t pos = core_str_find(base, needle);
    CHECK(test, pos != CORE_NPOS);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    core_buf_put(&buf, base.ptr, pos);
    core_buf_put_str(&buf, core_str_from_cstr(into));
    core_buf_put(&buf, base.ptr + pos + needle.len, base.len - pos - needle.len);
    deskplan_rules_expect(test, &buf, want);
}

static void deskplan_test_rules_non_clickable_same_ok(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan same_txt create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control title entry \"Title\"");
    deskplan_put_line(&buf, "control label text \"TITLE\"");
    deskplan_put_line(&buf, "control pub_lbl text \"PUBLISH\"");
    deskplan_put_line(&buf, "control send button \"Publish\"");
    deskplan_put_line(&buf, "screen form /new title label pub_lbl send");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step scroll label");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form pub_lbl");
    deskplan_rules_roundtrip(test, &buf);
}

static void deskplan_test_rules_clickable_pairs_refused(ctest_t *test) {
    static const char *const roles[5] = {"button", "link", "checkbox", "radio", "combo"};
    for (size_t idx = 0; idx < 5u; idx++) {
        core_buf_t buf;
        CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
        deskplan_put_line(&buf, "deskplan dup_role create 2");
        deskplan_put_line(&buf, "host form.test.example");
        deskplan_put_line(&buf, "start https://form.test.example/new");
        deskplan_put_line(&buf, "signed_in text \"Member\"");
        deskplan_put_line(&buf, "control send button \"Send\"");
        core_buf_put_str(&buf, core_str_from_cstr("control twin "));
        core_buf_put_str(&buf, core_str_from_cstr(roles[idx]));
        deskplan_put_line(&buf, " \"SEND\"");
        deskplan_put_line(&buf, "screen form /new send twin");
        deskplan_put_line(&buf, "step open form 0");
        deskplan_put_line(&buf, "gate send form 0");
        deskplan_put_line(&buf, "readback form send");
        deskplan_rules_expect(test, &buf, DESKPLAN_REFUSED_DUPLICATE);
    }
}

static void deskplan_rules_check_confusable(ctest_t *test, const char *latin, const char *cyrillic) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan conf_chk create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    core_buf_put_str(&buf, core_str_from_cstr("control one button "));
    deskplan_put_line(&buf, latin);
    core_buf_put_str(&buf, core_str_from_cstr("control two button "));
    deskplan_put_line(&buf, cyrillic);
    deskplan_put_line(&buf, "screen form /new one two");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "gate one form 0");
    deskplan_put_line(&buf, "readback form one");
    deskplan_rules_expect(test, &buf, DESKPLAN_REFUSED_DUPLICATE);
}

static void deskplan_test_rules_all_cyrillic_confusables(ctest_t *test) {
    static const char *const pairs[16][2] = {
        {"\"a\"", "\"\xD0\xB0\""}, {"\"b\"", "\"\xD0\xB2\""}, {"\"e\"", "\"\xD0\xB5\""}, {"\"k\"", "\"\xD0\xBA\""},
        {"\"m\"", "\"\xD0\xBC\""}, {"\"h\"", "\"\xD0\xBD\""}, {"\"o\"", "\"\xD0\xBE\""}, {"\"p\"", "\"\xD1\x80\""},
        {"\"c\"", "\"\xD1\x81\""}, {"\"t\"", "\"\xD1\x82\""}, {"\"y\"", "\"\xD1\x83\""}, {"\"x\"", "\"\xD1\x85\""},
        {"\"i\"", "\"\xD1\x96\""}, {"\"j\"", "\"\xD1\x98\""}, {"\"s\"", "\"\xD1\x95\""}, {"\"h\"", "\"\xD2\xBB\""},
    };
    static const char *const upper[16][2] = {
        {"\"a\"", "\"\xD0\x90\""}, {"\"b\"", "\"\xD0\x92\""}, {"\"e\"", "\"\xD0\x95\""}, {"\"k\"", "\"\xD0\x9A\""},
        {"\"m\"", "\"\xD0\x9C\""}, {"\"h\"", "\"\xD0\x9D\""}, {"\"o\"", "\"\xD0\x9E\""}, {"\"p\"", "\"\xD0\xA0\""},
        {"\"c\"", "\"\xD0\xA1\""}, {"\"t\"", "\"\xD0\xA2\""}, {"\"y\"", "\"\xD0\xA3\""}, {"\"x\"", "\"\xD0\xA5\""},
        {"\"i\"", "\"\xD0\x86\""}, {"\"j\"", "\"\xD0\x88\""}, {"\"s\"", "\"\xD0\x85\""}, {"\"h\"", "\"\xD2\xBA\""},
    };
    for (size_t idx = 0; idx < 16u; idx++) {
        deskplan_rules_check_confusable(test, pairs[idx][0], pairs[idx][1]);
        deskplan_rules_check_confusable(test, upper[idx][0], upper[idx][1]);
    }
}

static void deskplan_test_rules_gate_twin_step(ctest_t *test) {
    deskplan_rules_one_change(test, "step scroll title", "step scroll publish", DESKPLAN_REFUSED_GATE);
    deskplan_rules_one_change(test, "forbidden \"Delete\"", "forbidden \"Publish\"", DESKPLAN_REFUSED_FORBIDDEN);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan gate_twin create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control twin entry \"\xD0\xA0\xD0\x90\xD0\xA3\"");
    deskplan_put_line(&buf, "control send button \"Pay\"");
    deskplan_put_line(&buf, "screen form /new twin send");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step scroll twin");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form send");
    deskplan_rules_expect(test, &buf, DESKPLAN_REFUSED_GATE);
}

static void deskplan_test_rules_forbidden_twin_step(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan forb_twin create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control send button \"Publish\"");
    deskplan_put_line(&buf, "control pay button \"Pay\"");
    deskplan_put_line(&buf, "control ban text \"\xD0\xA0\xD0\x90\xD0\xA3\"");
    deskplan_put_line(&buf, "forbidden \"Pay\"");
    deskplan_put_line(&buf, "screen form /new send pay ban");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step scroll ban");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form send");
    deskplan_rules_expect(test, &buf, DESKPLAN_REFUSED_FORBIDDEN);
}

static void deskplan_rules_put_bans(core_buf_t *buf) {
    for (uint32_t idx = 0; idx < 8u; idx++) {
        core_buf_put_str(buf, core_str_from_cstr("control ban_"));
        core_buf_put_u64(buf, idx);
        core_buf_put_str(buf, core_str_from_cstr(" button \"Ban "));
        core_buf_put_u64(buf, idx);
        deskplan_put_line(buf, "\"");
    }
    for (uint32_t idx = 0; idx < 8u; idx++) {
        core_buf_put_str(buf, core_str_from_cstr("forbidden \"Ban "));
        core_buf_put_u64(buf, idx);
        deskplan_put_line(buf, "\"");
    }
    deskplan_put_line(buf, "screen form /new send ban_0 ban_1 ban_2 ban_3 ban_4 ban_5 ban_6 ban_7");
}

static void deskplan_test_rules_forbidden_order_and_bounds(ctest_t *test) {
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan forb_ok create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control send button \"Send\"");
    deskplan_rules_put_bans(&buf);
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form send");
    deskplan_rules_roundtrip(test, &buf);
    CHECK_EQ_U64(test, rules_plan.forbidden_count, 8);
    CHECK_EQ_STR(test, rules_plan.forbidden[0].text, "Ban 0");
    CHECK_EQ_STR(test, rules_plan.forbidden[7].text, "Ban 7");
    deskplan_rules_one_change(test, "forbidden \"Delete\"\n",
                              "forbidden \"Delete\"\nforbidden \"Don't\"\nforbidden \"don\xE2\x80\x99t\"\n",
                              DESKPLAN_REFUSED_DUPLICATE);
    deskplan_rules_one_change(test, "forbidden \"Delete\"\n",
                              "forbidden \"Delete\"\nforbidden \"DELETE\"\n",
                              DESKPLAN_REFUSED_DUPLICATE);
}

static void deskplan_test_rules_forbidden_refusals(ctest_t *test) {
    deskplan_rules_one_change(test,
                              "control title entry \"Title\"\n",
                              "forbidden \"Pay now\"\ncontrol title entry \"Title\"\n",
                              DESKPLAN_REFUSED_ORDER);
    deskplan_rules_one_change(test,
                              "screen live /event/\n",
                              "screen live /event/\nforbidden \"Pay now\"\n",
                              DESKPLAN_REFUSED_ORDER);
    deskplan_rules_one_change(test,
                              "forbidden \"Delete\"\n",
                              "forbidden \"One\"\nforbidden \"Two\"\nforbidden \"Three\"\nforbidden \"Four\"\n"
                              "forbidden \"Five\"\nforbidden \"Six\"\nforbidden \"Seven\"\nforbidden \"Eight\"\n"
                              "forbidden \"Nine\"\n",
                              DESKPLAN_REFUSED_BOUND);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan prep_noforb prepare 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/pay");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control title entry \"Title\"");
    deskplan_put_line(&buf, "screen form /pay title");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step type title title");
    deskplan_put_line(&buf, "compare title title");
    deskplan_put_line(&buf, "money total text \"Total\"");
    deskplan_put_line(&buf, "money limit approved");
    deskplan_rules_expect(test, &buf, DESKPLAN_REFUSED_FORBIDDEN);
}

static void deskplan_test_rules_combining_ranges(ctest_t *test) {
    static const char *const marks[10] = {
        "\"A\xCC\x80\"",
        "\"A\xCD\xAF\"",
        "\"A\xE1\xAA\xB0\"",
        "\"A\xE1\xAB\xBF\"",
        "\"A\xE1\xB7\x80\"",
        "\"A\xE1\xB7\xBF\"",
        "\"A\xE2\x83\x90\"",
        "\"A\xE2\x83\xBF\"",
        "\"A\xEF\xB8\xA0\"",
        "\"A\xEF\xB8\xAF\"",
    };
    for (size_t idx = 0; idx < 10u; idx++) {
        deskplan_rules_one_change(test, "\"Title\"", marks[idx], DESKPLAN_REFUSED_TEXT);
    }
}

static void deskplan_test_rules_paths_and_gate_screen(ctest_t *test) {
    deskplan_rules_one_change(test, "screen live /event/", "screen live /v1.2/item_~-a/Z/", DESKPLAN_OK);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /new%2f", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /event/?x", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /./", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /a/.", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /a/..", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /a/../b", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "screen live /event/", "screen live /a//b", DESKPLAN_REFUSED_PATH);
    deskplan_rules_one_change(test, "start https://form.test.example/new",
                              "start https://form.test.example/", DESKPLAN_REFUSED_URL);
    deskplan_rules_one_change(test, "start https://form.test.example/new",
                              "start https://form.test.example/new?publish=1", DESKPLAN_REFUSED_URL);
    deskplan_rules_one_change(test, "start https://form.test.example/new",
                              "start https://form.test.example//other.example", DESKPLAN_REFUSED_URL);
    deskplan_rules_one_change(test, "start https://form.test.example/new",
                              "start https://form.test.example/../", DESKPLAN_REFUSED_URL);
    deskplan_rules_one_change(test, "start https://form.test.example/new",
                              "start https://form.test.example/new\\x", DESKPLAN_REFUSED_URL);
    deskplan_rules_one_change(test, "gate publish form 15000", "gate publish live 15000", DESKPLAN_REFUSED_GATE);
    deskplan_rules_one_change(test, "step open form 8000\n",
                              "step open form 8000\nstep open live 1000\n", DESKPLAN_REFUSED_GATE);
}

static void deskplan_test_rules_hosts_and_wildcards(ctest_t *test) {
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.shop.co.uk", DESKPLAN_OK);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.com.au", DESKPLAN_REFUSED_WILDCARD);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.net.nz", DESKPLAN_REFUSED_WILDCARD);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.org.uk", DESKPLAN_REFUSED_WILDCARD);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.gov.uk", DESKPLAN_REFUSED_WILDCARD);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.edu.au", DESKPLAN_REFUSED_WILDCARD);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.ac.uk", DESKPLAN_REFUSED_WILDCARD);
    deskplan_rules_one_change(test, "host *.media.test.example", "host a.b1", DESKPLAN_REFUSED_HOST);
    deskplan_rules_one_change(test, "host *.media.test.example", "host 127.1", DESKPLAN_REFUSED_HOST);
    deskplan_rules_one_change(test, "host *.media.test.example", "host 2130706433", DESKPLAN_REFUSED_HOST);
    deskplan_rules_one_change(test, "host *.media.test.example", "host a.b", DESKPLAN_REFUSED_HOST);
    deskplan_rules_one_change(test, "host *.media.test.example", "host *.co.12", DESKPLAN_REFUSED_HOST);
}

static void deskplan_test_rules_radio(ctest_t *test) {
    deskplan_rules_one_change(test, "step check agree", "step click agree", DESKPLAN_OK);
    deskplan_rules_one_change(test, "step type title title", "step type agree title", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_rules_one_change(test, "step select kind \"Party\"", "step select agree \"Party\"", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_rules_one_change(test, "step upload picture image_1 \"image_1.png\"",
                              "step upload agree image_1 \"image_1.png\"", DESKPLAN_REFUSED_CONTROL_KIND);
    deskplan_rules_one_change(test, "gate publish form 15000", "gate agree form 15000", DESKPLAN_REFUSED_CONTROL_KIND);
}

static void deskplan_test_rules_multi_compare(ctest_t *test) {
    deskplan_rules_one_change(test,
                              "step type title title\n",
                              "step type title title\nstep type title short_text\n",
                              DESKPLAN_REFUSED_COMPARE);
    deskplan_rules_one_change(test,
                              "compare title title\n",
                              "compare title title\ncompare title short_text\n",
                              DESKPLAN_REFUSED_COMPARE);
    core_buf_t buf;
    CHECK(test, core_buf_init(&buf, rules_room, sizeof rules_room));
    deskplan_put_line(&buf, "deskplan two_cmp create 2");
    deskplan_put_line(&buf, "host form.test.example");
    deskplan_put_line(&buf, "start https://form.test.example/new");
    deskplan_put_line(&buf, "signed_in text \"Member\"");
    deskplan_put_line(&buf, "control title entry \"Title\"");
    deskplan_put_line(&buf, "control send button \"Publish\"");
    deskplan_put_line(&buf, "screen form /new title send");
    deskplan_put_line(&buf, "step open form 0");
    deskplan_put_line(&buf, "step type title title");
    deskplan_put_line(&buf, "step type title short_text");
    deskplan_put_line(&buf, "compare title title");
    deskplan_put_line(&buf, "compare title short_text");
    deskplan_put_line(&buf, "gate send form 0");
    deskplan_put_line(&buf, "readback form title");
    deskplan_rules_roundtrip(test, &buf);
}

CTEST_SUITE("deskplan_rules",
            {"rules_non_clickable_same_ok", deskplan_test_rules_non_clickable_same_ok},
            {"rules_clickable_pairs_refused", deskplan_test_rules_clickable_pairs_refused},
            {"rules_all_cyrillic_confusables", deskplan_test_rules_all_cyrillic_confusables},
            {"rules_gate_twin_step", deskplan_test_rules_gate_twin_step},
            {"rules_forbidden_twin_step", deskplan_test_rules_forbidden_twin_step},
            {"rules_forbidden_order_and_bounds", deskplan_test_rules_forbidden_order_and_bounds},
            {"rules_forbidden_refusals", deskplan_test_rules_forbidden_refusals},
            {"rules_combining_ranges", deskplan_test_rules_combining_ranges},
            {"rules_paths_and_gate_screen", deskplan_test_rules_paths_and_gate_screen},
            {"rules_hosts_and_wildcards", deskplan_test_rules_hosts_and_wildcards},
            {"rules_radio", deskplan_test_rules_radio},
            {"rules_multi_compare", deskplan_test_rules_multi_compare})
