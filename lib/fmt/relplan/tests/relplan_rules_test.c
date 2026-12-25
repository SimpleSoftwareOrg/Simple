#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/relplan/tests/relplan_kit.h"

enum { ROOM_SIZE = RELPLAN_BYTES + 2 };

static relplan plan;
static relplan_refusal why;
static char build_room[ROOM_SIZE];
static core_buf_t build_buf;

static core_str_t make_plan(const char *body) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\n"));
    core_buf_put_str(&build_buf, core_str_from_cstr(body));
    core_buf_put_str(&build_buf, core_str_from_cstr("end\n"));
    return core_buf_str(&build_buf);
}

typedef struct want_rule {
    relplan_reason reason;
    uint32_t line;
} want_rule;

static void check_refused(ctest_t *test, relplan_way way, const char *body, want_rule want) {
    CHECK(test, !relplan_read(make_plan(body), way, &plan, &why));
    CHECK_EQ_U64(test, plan.count, 0u);
    CHECK_EQ_U64(test, why.reason, want.reason);
    CHECK_EQ_U64(test, why.line, want.line);
}

static void check_word(ctest_t *test, const char *word) {
    CHECK(test, core_str_eq(why.word, core_str_from_cstr(word)));
}

static void check_after_refused(ctest_t *test, const char *beginning, const char *lines, want_rule want) {
    relplan_request request = {
        .way = RELPLAN_FILE,
        .beginning = core_str_from_cstr(beginning),
        .lines = core_str_from_cstr(lines)
    };
    CHECK(test, !relplan_after(&request, &plan, &why));
    CHECK_EQ_U64(test, plan.count, 0u);
    CHECK_EQ_U64(test, why.reason, want.reason);
    CHECK_EQ_U64(test, why.line, want.line);
}

static void t_a_share_that_shrinks_is_refused(ctest_t *test) {
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep share 5%\n",
                  (want_rule){RELPLAN_SHRINKS, 5u});
    check_word(test, "share");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep share 10%\n",
                  (want_rule){RELPLAN_SHRINKS, 5u});
    check_word(test, "share");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep share country=826\nstep share 5%\n",
                  (want_rule){RELPLAN_SHRINKS, 6u});
    check_word(test, "share");
}

static void t_a_second_property_is_refused(ctest_t *test) {
    check_refused(test, RELPLAN_FILE,
                  "step shadow\nstep person\nstep share country=826\nstep share 10%\nstep share country=250\n",
                  (want_rule){RELPLAN_SECOND_PROPERTY, 6u});
    check_word(test, "country");
    check_refused(test, RELPLAN_FILE,
                  "step shadow\nstep person\nstep share country=826\nstep share country=826\n",
                  (want_rule){RELPLAN_SECOND_PROPERTY, 5u});
    check_word(test, "country");
}

static void t_attach_before_all_is_refused(ctest_t *test) {
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep attach\n", (want_rule){RELPLAN_OUT_OF_PLACE, 4u});
    check_word(test, "attach");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep attach\nstep all\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 5u});
    check_word(test, "attach");
    check_refused(test, RELPLAN_FILE,
                  "step shadow\nstep person\nstep share 10%\nstep all\nstep attach\nstep attach\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 7u});
    check_word(test, "attach");
}

static void t_nothing_but_attach_follows_all(ctest_t *test) {
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep all\nstep share 50%\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 6u});
    check_word(test, "share");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep all\nstep all\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 6u});
    check_word(test, "all");
}

static void t_all_never_follows_the_person_directly(ctest_t *test) {
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep all\n", (want_rule){RELPLAN_NO_SHARE, 4u});
    check_word(test, "all");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep copy\nstep all\n", (want_rule){RELPLAN_NO_SHARE, 4u});
    check_word(test, "all");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep all\n", (want_rule){RELPLAN_NO_SHARE, 3u});
    check_word(test, "all");
    check_refused(test, RELPLAN_FILE, "step all\n", (want_rule){RELPLAN_NO_SHARE, 2u});
    check_word(test, "all");
}

static void t_the_person_comes_once_behind_the_shadow(ctest_t *test) {
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep person\n", (want_rule){RELPLAN_OUT_OF_PLACE, 4u});
    check_word(test, "person");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep copy\n", (want_rule){RELPLAN_OUT_OF_PLACE, 4u});
    check_word(test, "copy");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep person\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 5u});
    check_word(test, "person");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep copy\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 5u});
    check_word(test, "copy");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep shadow\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 5u});
    check_word(test, "shadow");
    check_refused(test, RELPLAN_FILE, "step person\n", (want_rule){RELPLAN_OUT_OF_PLACE, 2u});
    check_word(test, "person");
    check_refused(test, RELPLAN_FILE, "step copy\n", (want_rule){RELPLAN_OUT_OF_PLACE, 2u});
    check_word(test, "copy");
}

static void t_a_figure_after_all_is_refused(ctest_t *test) {
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person\nstep share 10%\nstep all good errors=a\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 5u});
    check_word(test, "a");
    check_refused(test, RELPLAN_FILE, "step shadow good errors=a\nstep person\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 2u});
    check_word(test, "a");
    check_refused(test, RELPLAN_FILE, "step shadow\nstep person good errors=a\n",
                  (want_rule){RELPLAN_OUT_OF_PLACE, 3u});
    check_word(test, "a");
}

static void t_a_plan_for_a_switch_knows_no_shadow(ctest_t *test) {
    check_refused(test, RELPLAN_SWITCH, "step shadow\nstep person\n", (want_rule){RELPLAN_NOT_FOR_A_SWITCH, 2u});
    check_word(test, "shadow");
    check_refused(test, RELPLAN_SWITCH, "step copy\n", (want_rule){RELPLAN_NOT_FOR_A_SWITCH, 2u});
    check_word(test, "copy");
    check_refused(test, RELPLAN_SWITCH, "step person\nstep share 10% good\n",
                  (want_rule){RELPLAN_NOT_FOR_A_SWITCH, 3u});
    check_word(test, "good");
    check_refused(test, RELPLAN_SWITCH, "step person answers 5\n", (want_rule){RELPLAN_NOT_FOR_A_SWITCH, 2u});
    check_word(test, "answers");
    check_refused(test, RELPLAN_SWITCH, "step person\nstep share 10%\nstep all\nstep attach\n",
                  (want_rule){RELPLAN_NOT_FOR_A_SWITCH, 5u});
    check_word(test, "attach");
    CHECK(test, relplan_read(make_plan("step person\nstep share 10% wait 1d\nstep all\n"),
                             RELPLAN_SWITCH, &plan, &why));
    check_refused(test, RELPLAN_SWITCH, "step person\nstep all\n", (want_rule){RELPLAN_NO_SHARE, 3u});
    check_refused(test, RELPLAN_SWITCH, "step person\nstep person\n", (want_rule){RELPLAN_OUT_OF_PLACE, 3u});
}

static void check_wait_for_all(ctest_t *test, const char *words, relplan_wait expected) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\nstep shadow\nstep person\nstep share 10%"));
    if (words[0] != '\0') {
        core_buf_put_char(&build_buf, ' ');
        core_buf_put_str(&build_buf, core_str_from_cstr(words));
    }
    core_buf_put_str(&build_buf, core_str_from_cstr("\nstep all\nend\n"));
    CHECK(test, relplan_read(core_buf_str(&build_buf), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, relplan_waits(&plan, 3u), expected);
}

static void check_waits_all_ways(ctest_t *test) {
    CHECK(test, relplan_read(make_plan("step shadow\nstep person wait 1d\nstep share 10%\nstep share 20%\n"),
                             RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, relplan_waits(&plan, 2u), RELPLAN_WAITS_YES);
    CHECK_EQ_U64(test, relplan_waits(&plan, 3u), RELPLAN_WAITS_NO);
    CHECK(test, relplan_read(make_plan("step shadow\nstep copy wait 1d\nstep share 10%\nstep share 20%\n"),
                             RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, relplan_waits(&plan, 1u), RELPLAN_WAITS_NO);
    CHECK_EQ_U64(test, relplan_waits(&plan, 2u), RELPLAN_WAITS_YES);
    CHECK_EQ_U64(test, relplan_waits(&plan, 3u), RELPLAN_WAITS_NO);
    CHECK(test, relplan_read(make_plan("step shadow yes\nstep person\n"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, relplan_waits(&plan, 1u), RELPLAN_WAITS_YES);
    CHECK(test, relplan_read(make_plan("step share 10%\n"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, relplan_waits(&plan, 0u), RELPLAN_WAITS_YES);
    CHECK(test, relplan_read(make_plan("step person\nstep share 10% wait 1d\nstep share 50%\nstep all\n"),
                             RELPLAN_SWITCH, &plan, &why));
    CHECK_EQ_U64(test, relplan_waits(&plan, 0u), RELPLAN_WAITS_NO);
    CHECK_EQ_U64(test, relplan_waits(&plan, 1u), RELPLAN_WAITS_YES);
    CHECK_EQ_U64(test, relplan_waits(&plan, 2u), RELPLAN_WAITS_NO);
    CHECK_EQ_U64(test, relplan_waits(&plan, 3u), RELPLAN_WAITS_YES);
    CHECK_EQ_U64(test, relplan_waits(NULL, 0u), RELPLAN_WAITS_YES);
}

static void t_which_step_waits(ctest_t *test) {
    static const relplan_wait example_waits[] = {
        RELPLAN_WAITS_NO, RELPLAN_WAITS_NO, RELPLAN_WAITS_YES, RELPLAN_WAITS_NO,
        RELPLAN_WAITS_YES, RELPLAN_WAITS_UNLESS_GOOD, RELPLAN_WAITS_YES, RELPLAN_WAITS_YES
    };
    CHECK(test, relplan_read(core_str_from_cstr(RELPLAN_EXAMPLE), RELPLAN_FILE, &plan, &why));
    for (uint32_t place = 0u; place < 8u; place++) {
        CHECK_EQ_U64(test, relplan_waits(&plan, place), example_waits[place]);
    }
    check_wait_for_all(test, "wait 1d good", RELPLAN_WAITS_UNLESS_GOOD);
    check_wait_for_all(test, "wait 24h good", RELPLAN_WAITS_UNLESS_GOOD);
    check_wait_for_all(test, "wait 2d good", RELPLAN_WAITS_UNLESS_GOOD);
    check_wait_for_all(test, "wait 1439m good", RELPLAN_WAITS_YES);
    check_wait_for_all(test, "wait 1h good", RELPLAN_WAITS_YES);
    check_wait_for_all(test, "good", RELPLAN_WAITS_YES);
    check_wait_for_all(test, "wait 1d", RELPLAN_WAITS_YES);
    check_wait_for_all(test, "wait 1d good yes", RELPLAN_WAITS_YES);
    check_wait_for_all(test, "", RELPLAN_WAITS_YES);
    check_waits_all_ways(test);
}

static void check_bad_requests(ctest_t *test, const char *beg) {
    check_after_refused(test, beg, "step share 50%\nstep person\n", (want_rule){RELPLAN_NOT_IN_A_REQUEST, 2u});
    check_word(test, "person");
    check_after_refused(test, beg, "step shadow\n", (want_rule){RELPLAN_NOT_IN_A_REQUEST, 1u});
    check_word(test, "shadow");
    check_after_refused(test, beg, "step share 10%\nstep copy\n", (want_rule){RELPLAN_NOT_IN_A_REQUEST, 2u});
    check_word(test, "copy");
    check_after_refused(test, beg, "", (want_rule){RELPLAN_EMPTY, 0u});
    check_after_refused(test, beg, "step share 10%", (want_rule){RELPLAN_CUT, 1u});
    check_after_refused(test, beg, "step share 10%\nstep share 5%\n", (want_rule){RELPLAN_SHRINKS, 2u});
    check_after_refused(test, beg, "step attach\n", (want_rule){RELPLAN_OUT_OF_PLACE, 1u});
    check_after_refused(test, beg, "relplan 1\nstep all\n", (want_rule){RELPLAN_UNKNOWN_WORD, 1u});
    check_word(test, "relplan");
}

static void check_bad_beginnings(ctest_t *test) {
    check_after_refused(test, "step shadow\n", "step share 10%\n", (want_rule){RELPLAN_BAD_BEGINNING, 1u});
    check_after_refused(test, "step person\n", "step share 10%\n", (want_rule){RELPLAN_BAD_BEGINNING, 1u});
    check_after_refused(test, "step shadow wait 2h answers 500\nstep person\nstep share 10%\n",
                        "step share 20%\n", (want_rule){RELPLAN_BAD_BEGINNING, 3u});
    check_after_refused(test, "", "step share 10%\n", (want_rule){RELPLAN_BAD_BEGINNING, 0u});
    check_after_refused(test, "step shadow\nstep parson\n", "step share 10%\n", (want_rule){RELPLAN_BAD_BEGINNING, 2u});
    CHECK(test, !relplan_after(NULL, &plan, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_BAD_ARGUMENT);
}

static void t_a_request_is_joined_behind_the_beginning(ctest_t *test) {
    const char *beg = "step shadow wait 2h answers 500\nstep person\n";
    relplan_request request = {
        .way = RELPLAN_FILE,
        .beginning = core_str_from_cstr(beg),
        .lines = core_str_from_cstr("step share 10% wait 1d\nstep all\n")
    };
    CHECK(test, relplan_after(&request, &plan, &why));
    CHECK(test, !plan.added);
    CHECK_EQ_U64(test, plan.count, 4u);
    CHECK_EQ_U64(test, plan.steps[0].kind, RELPLAN_SHADOW);
    CHECK_EQ_U64(test, plan.steps[1].kind, RELPLAN_PERSON);
    CHECK_EQ_U64(test, plan.steps[2].parts, 1000u);
    CHECK_EQ_U64(test, plan.steps[3].kind, RELPLAN_ALL);
    CHECK_EQ_U64(test, plan.steps[0].line, 1u);
    CHECK_EQ_U64(test, plan.steps[1].line, 2u);
    CHECK_EQ_U64(test, plan.steps[2].line, 1u);
    CHECK_EQ_U64(test, plan.steps[3].line, 2u);
    check_bad_requests(test, beg);
    check_bad_beginnings(test);
}

static void check_fourteen_requests(ctest_t *test, const char *beg) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    for (uint32_t idx = 0u; idx < 14u; idx++) {
        core_buf_put_str(&build_buf, core_str_from_cstr("step all\n"));
    }
    check_after_refused(test, beg, core_buf_cstr(&build_buf), (want_rule){RELPLAN_TOO_MANY, 1u});
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    for (uint32_t percent = 1u; percent <= 14u; percent++) {
        core_buf_put_str(&build_buf, core_str_from_cstr("step share "));
        core_buf_put_u64(&build_buf, percent);
        core_buf_put_str(&build_buf, core_str_from_cstr("%\n"));
    }
    relplan_request request = {
        .way = RELPLAN_FILE,
        .beginning = core_str_from_cstr(beg),
        .lines = core_buf_str(&build_buf)
    };
    CHECK(test, relplan_after(&request, &plan, &why));
    CHECK_EQ_U64(test, plan.count, 16u);
    CHECK(test, !plan.added);
}

static void check_switch_all_at_once(ctest_t *test) {
    relplan_request sw_req = {
        .way = RELPLAN_SWITCH,
        .beginning = core_str_from_cstr("step person\n"),
        .lines = core_str_from_cstr("step all\n")
    };
    CHECK(test, relplan_after(&sw_req, &plan, &why));
    CHECK(test, plan.added);
    CHECK(test, !plan.steps[1].good);
    CHECK_EQ_U64(test, relplan_waits(&plan, 0u), RELPLAN_WAITS_NO);
    CHECK_EQ_U64(test, relplan_waits(&plan, 1u), RELPLAN_WAITS_YES);
    CHECK_EQ_U64(test, relplan_waits(&plan, 2u), RELPLAN_WAITS_YES);
}

static void t_all_at_once_gets_a_day_at_ten_percent(ctest_t *test) {
    const char *beg = "step shadow wait 2h answers 500\nstep person\n";
    relplan_request request = {
        .way = RELPLAN_FILE,
        .beginning = core_str_from_cstr(beg),
        .lines = core_str_from_cstr("step all wait 1d\nstep attach\n")
    };
    CHECK(test, relplan_after(&request, &plan, &why));
    CHECK(test, plan.added);
    CHECK_EQ_U64(test, plan.count, 5u);
    CHECK_EQ_U64(test, plan.steps[2].parts, 1000u);
    CHECK_EQ_U64(test, plan.steps[2].wait_s, 86400u);
    CHECK(test, plan.steps[2].good);
    CHECK_EQ_U64(test, plan.steps[2].line, 1u);
    CHECK_EQ_U64(test, plan.steps[3].line, 1u);
    CHECK_EQ_U64(test, plan.steps[4].line, 2u);
    CHECK_EQ_U64(test, relplan_waits(&plan, 2u), RELPLAN_WAITS_YES);
    CHECK_EQ_U64(test, relplan_waits(&plan, 3u), RELPLAN_WAITS_UNLESS_GOOD);
    CHECK_EQ_U64(test, relplan_waits(&plan, 4u), RELPLAN_WAITS_YES);
    check_switch_all_at_once(test);
    check_fourteen_requests(test, beg);
}

static void t_no_person_and_no_reason_is_refused(ctest_t *test) {
    CHECK(test, relplan_read(make_plan("step shadow\nstep share 10%\nstep all\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, !relplan_fits(&plan, core_str_from_cstr(""), &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_NO_PERSON);
    CHECK_EQ_U64(test, why.line, 3u);
    check_word(test, "share");
    CHECK(test, relplan_read(make_plan("step share 10%\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, !relplan_fits(&plan, core_str_from_cstr(""), &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_NO_PERSON);
    CHECK_EQ_U64(test, why.line, 2u);
    check_word(test, "share");
    CHECK(test, relplan_read(make_plan("step shadow\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, relplan_fits(&plan, core_str_from_cstr(""), &why));
    CHECK(test, relplan_read(make_plan("step shadow\nstep person\nstep share 10%\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, relplan_fits(&plan, core_str_from_cstr(""), &why));
    CHECK(test, !relplan_fits(NULL, core_str_from_cstr(""), &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_BAD_ARGUMENT);
}

static void check_no_real_user_fits(ctest_t *test, core_str_t reason) {
    CHECK(test, relplan_read(make_plan("step shadow\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, relplan_fits(&plan, reason, &why));
    CHECK(test, relplan_read(make_plan("step shadow\nstep copy\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, relplan_fits(&plan, reason, &why));
}

static void t_a_reason_gives_a_copy_and_then_a_share(ctest_t *test) {
    core_str_t reason = core_str_from_cstr("shared");
    CHECK(test, relplan_read(make_plan("step shadow\nstep copy\nstep share 10%\nstep all\n"),
                             RELPLAN_FILE, &plan, &why));
    CHECK(test, relplan_fits(&plan, reason, &why));
    CHECK(test, !relplan_fits(&plan, core_str_from_cstr(""), &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_NO_REASON);
    CHECK_EQ_U64(test, why.line, 3u);
    check_word(test, "copy");
    CHECK(test, relplan_read(make_plan("step shadow\nstep person\nstep share 10%\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, !relplan_fits(&plan, reason, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_NOT_FOR_ONE_PERSON);
    CHECK_EQ_U64(test, why.line, 3u);
    check_word(test, "person");
    CHECK(test, relplan_read(make_plan("step shadow\nstep share 10%\n"), RELPLAN_FILE, &plan, &why));
    CHECK(test, !relplan_fits(&plan, reason, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_NO_COPY);
    CHECK_EQ_U64(test, why.line, 3u);
    check_word(test, "share");
    check_no_real_user_fits(test, reason);
}

static void t_an_unknown_figure_is_refused_with_its_line(ctest_t *test) {
    core_str_t found[] = {core_str_from_cstr("order.refused")};
    core_str_t other[] = {core_str_from_cstr("order.lost")};
    core_str_t alpha[] = {core_str_from_cstr("a")};
    relplan_names good_list = {found, 1u};
    relplan_names lost_list = {other, 1u};
    relplan_names empty_list = {NULL, 0u};
    relplan_names alpha_list = {alpha, 1u};
    CHECK(test, relplan_read(core_str_from_cstr(RELPLAN_EXAMPLE), RELPLAN_FILE, &plan, &why));
    CHECK(test, relplan_check(&plan, &good_list, &why));
    CHECK(test, !relplan_check(&plan, &lost_list, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_UNKNOWN_FIGURE);
    CHECK_EQ_U64(test, why.line, 4u);
    check_word(test, "order.refused");
    CHECK(test, !relplan_check(&plan, &empty_list, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_UNKNOWN_FIGURE);
    CHECK_EQ_U64(test, why.line, 4u);
    check_word(test, "order.refused");
    CHECK(test, relplan_read(make_plan("step shadow\nstep person\nstep share 10%\nstep share 20% good errors=a errors=b\n"),
                             RELPLAN_FILE, &plan, &why));
    CHECK(test, !relplan_check(&plan, &alpha_list, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_UNKNOWN_FIGURE);
    CHECK_EQ_U64(test, why.line, 5u);
    check_word(test, "b");
    CHECK(test, !relplan_check(NULL, &alpha_list, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_BAD_ARGUMENT);
}

CTEST_SUITE("relplan_rules",
            {"a_share_that_shrinks_is_refused", t_a_share_that_shrinks_is_refused},
            {"a_second_property_is_refused", t_a_second_property_is_refused},
            {"attach_before_all_is_refused", t_attach_before_all_is_refused},
            {"nothing_but_attach_follows_all", t_nothing_but_attach_follows_all},
            {"all_never_follows_the_person_directly", t_all_never_follows_the_person_directly},
            {"the_person_comes_once_behind_the_shadow", t_the_person_comes_once_behind_the_shadow},
            {"a_figure_after_all_is_refused", t_a_figure_after_all_is_refused},
            {"a_plan_for_a_switch_knows_no_shadow", t_a_plan_for_a_switch_knows_no_shadow},
            {"which_step_waits", t_which_step_waits},
            {"a_request_is_joined_behind_the_beginning", t_a_request_is_joined_behind_the_beginning},
            {"all_at_once_gets_a_day_at_ten_percent", t_all_at_once_gets_a_day_at_ten_percent},
            {"no_person_and_no_reason_is_refused", t_no_person_and_no_reason_is_refused},
            {"a_reason_gives_a_copy_and_then_a_share", t_a_reason_gives_a_copy_and_then_a_share},
            {"an_unknown_figure_is_refused_with_its_line", t_an_unknown_figure_is_refused_with_its_line})
