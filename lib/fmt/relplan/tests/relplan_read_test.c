#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/relplan/tests/relplan_kit.h"

enum { ROOM_SIZE = RELPLAN_BYTES + 2 };

static relplan plan;
static relplan again;
static relplan_refusal why;
static char room[ROOM_SIZE];
static core_buf_t out_buf;
static char second_room[ROOM_SIZE];
static core_buf_t second_buf;
static char build_room[ROOM_SIZE];
static core_buf_t build_buf;

static core_str_t make_plan_text(const char *body) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\n"));
    core_buf_put_str(&build_buf, core_str_from_cstr(body));
    core_buf_put_str(&build_buf, core_str_from_cstr("end\n"));
    return core_buf_str(&build_buf);
}

static core_str_t row_text(const char *extra) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\nstep share 10% "));
    core_buf_put_str(&build_buf, core_str_from_cstr(extra));
    core_buf_put_str(&build_buf, core_str_from_cstr("\nend\n"));
    return core_buf_str(&build_buf);
}

typedef struct want_refusal {
    relplan_reason reason;
    uint32_t line;
    const char *word;
} want_refusal;

static void check_refused(ctest_t *test, core_str_t text, want_refusal want) {
    CHECK(test, !relplan_read(text, RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.count, 0u);
    CHECK_EQ_U64(test, why.reason, want.reason);
    CHECK_EQ_U64(test, why.line, want.line);
    CHECK(test, core_str_eq(why.word, core_str_from_cstr(want.word)));
}

static void check_written_body(ctest_t *test, core_str_t text, const char *expected) {
    CHECK(test, relplan_read(text, RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_OK);
    (void)core_buf_init(&out_buf, room, sizeof room);
    CHECK(test, relplan_write(&plan, &out_buf));
    core_str_t want = make_plan_text(expected);
    CHECK(test, core_str_eq(core_buf_str(&out_buf), want));
}

static void t_every_row_of_the_example_is_read_and_written_to_the_same_bytes(ctest_t *test) {
    core_str_t example = core_str_from_cstr(RELPLAN_EXAMPLE);
    CHECK_EQ_U64(test, example.len, 218u);
    CHECK(test, relplan_read(example, RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.count, 7u);
    (void)core_buf_init(&out_buf, room, sizeof room);
    CHECK(test, relplan_write(&plan, &out_buf));
    CHECK_EQ_U64(test, core_buf_len(&out_buf), 218u);
    CHECK(test, core_str_eq(core_buf_str(&out_buf), example));
    CHECK(test, relplan_read(core_buf_str(&out_buf), RELPLAN_FILE, &again, &why));
    CHECK_EQ_U64(test, again.count, 7u);
    (void)core_buf_init(&second_buf, second_room, sizeof second_room);
    CHECK(test, relplan_write(&again, &second_buf));
    CHECK_EQ_U64(test, core_buf_len(&second_buf), 218u);
    CHECK(test, core_str_eq(core_buf_str(&second_buf), example));
}

static void t_the_example_gives_these_steps(ctest_t *test) {
    CHECK(test, relplan_read(core_str_from_cstr(RELPLAN_EXAMPLE), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].line, 2u);
    CHECK_EQ_U64(test, plan.steps[0].wait_s, 7200u);
    CHECK_EQ_U64(test, plan.steps[0].answers, 500u);
    CHECK(test, core_str_eq(plan.steps[2].property, core_str_from_cstr("country")));
    CHECK_EQ_U64(test, plan.steps[2].value, 826u);
    CHECK_EQ_U64(test, plan.steps[2].parts, 0u);
    CHECK_EQ_U64(test, plan.steps[2].figure_count, 1u);
    CHECK(test, core_str_eq(plan.steps[2].figures[0].name, core_str_from_cstr("order.refused")));
    CHECK_EQ_U64(test, plan.steps[2].figures[0].most, 120u);
    CHECK_EQ_U64(test, plan.steps[2].figures[0].cases, 300u);
    CHECK_EQ_U64(test, plan.steps[3].parts, 1000u);
    CHECK(test, plan.steps[3].yes);
    CHECK_EQ_U64(test, plan.steps[4].parts, 5000u);
    CHECK_EQ_U64(test, plan.steps[4].wait_s, 86400u);
    CHECK(test, plan.steps[4].good);
    CHECK_EQ_U64(test, plan.steps[6].kind, RELPLAN_ATTACH);
    CHECK_EQ_U64(test, plan.steps[6].line, 8u);
}

static void check_bad_shares(ctest_t *test) {
    static const char *const bad_numbers[] = {"0%", "100%", "12.505%", "010%", "%", "-5%",
                                              "country=0", "country=", "country=4294967296"};
    for (size_t idx = 0; idx < sizeof bad_numbers / sizeof bad_numbers[0]; idx++) {
        (void)core_buf_init(&build_buf, build_room, sizeof build_room);
        core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\nstep share "));
        core_buf_put_str(&build_buf, core_str_from_cstr(bad_numbers[idx]));
        core_buf_put_str(&build_buf, core_str_from_cstr("\nend\n"));
        check_refused(test, core_buf_str(&build_buf), (want_refusal){RELPLAN_BAD_NUMBER, 2u, bad_numbers[idx]});
    }
    check_refused(test, make_plan_text("step share country\n"), (want_refusal){RELPLAN_BAD_NAME, 2u, "country"});
    check_refused(test, make_plan_text("step share order.country=1\n"),
                  (want_refusal){RELPLAN_BAD_NAME, 2u, "order.country=1"});
    const char *long_bad = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa=1";
    check_refused(test, make_plan_text("step share aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa=1\n"),
                  (want_refusal){RELPLAN_BAD_NAME, 2u, long_bad});
    CHECK(test, relplan_read(make_plan_text("step share aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa=1\n"),
                             RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].property.len, 47u);
}

static void t_a_share_has_a_property_or_a_percentage(ctest_t *test) {
    CHECK(test, relplan_read(make_plan_text("step share 0.01%\n"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].parts, 1u);
    CHECK(test, relplan_read(make_plan_text("step share 99.99%\n"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].parts, 9999u);
    check_written_body(test, make_plan_text("step share 12.50%\n"), "step share 12.5%\n");
    CHECK_EQ_U64(test, plan.steps[0].parts, 1250u);
    CHECK(test, relplan_read(make_plan_text("step share country=4294967295\n"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].value, 4294967295u);
    check_bad_shares(test);
}

static void t_a_wait_is_minutes_hours_or_days(ctest_t *test) {
    check_written_body(test, row_text("wait 1m"), "step share 10% wait 1m\n");
    CHECK_EQ_U64(test, plan.steps[0].wait_s, 60u);
    check_written_body(test, row_text("wait 24h"), "step share 10% wait 1d\n");
    CHECK_EQ_U64(test, plan.steps[0].wait_s, 86400u);
    check_written_body(test, row_text("wait 1439m"), "step share 10% wait 1439m\n");
    CHECK_EQ_U64(test, plan.steps[0].wait_s, 86340u);
    check_written_body(test, row_text("wait 60m"), "step share 10% wait 1h\n");
    CHECK_EQ_U64(test, plan.steps[0].wait_s, 3600u);
    check_written_body(test, row_text("wait 365d"), "step share 10% wait 365d\n");
    CHECK_EQ_U64(test, plan.steps[0].wait_s, 31536000u);
    static const char *const bad_waits[] = {"0m", "366d", "525601m", "5", "5s", "d"};
    for (size_t idx = 0; idx < sizeof bad_waits / sizeof bad_waits[0]; idx++) {
        (void)core_buf_init(&build_buf, build_room, sizeof build_room);
        core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\nstep share 10% wait "));
        core_buf_put_str(&build_buf, core_str_from_cstr(bad_waits[idx]));
        core_buf_put_str(&build_buf, core_str_from_cstr("\nend\n"));
        check_refused(test, core_buf_str(&build_buf), (want_refusal){RELPLAN_BAD_NUMBER, 2u, bad_waits[idx]});
    }
}

static void t_a_figure_has_usual_numbers(ctest_t *test) {
    check_written_body(test, row_text("good errors=a"), "step share 10% good errors=a\n");
    CHECK_EQ_U64(test, plan.steps[0].figures[0].most, 200u);
    CHECK_EQ_U64(test, plan.steps[0].figures[0].cases, 200u);
    check_written_body(test, row_text("good errors=a max=2.00 cases=200"), "step share 10% good errors=a\n");
    check_written_body(test, row_text("good errors=a cases=20 max=1.05"),
                       "step share 10% good errors=a max=1.05 cases=20\n");
    check_written_body(test, row_text("good errors=a max=1.00"), "step share 10% good errors=a max=1\n");
    check_written_body(test, row_text("good errors=a max=16"), "step share 10% good errors=a max=16\n");
    check_written_body(test, row_text("good errors=a cases=1000000"),
                       "step share 10% good errors=a cases=1000000\n");
    static const char *const bad_values[] = {"max=0.99", "max=16.01", "max=1.234", "cases=19", "cases=1000001"};
    for (size_t idx = 0; idx < sizeof bad_values / sizeof bad_values[0]; idx++) {
        (void)core_buf_init(&build_buf, build_room, sizeof build_room);
        core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\nstep share 10% good errors=a "));
        core_buf_put_str(&build_buf, core_str_from_cstr(bad_values[idx]));
        core_buf_put_str(&build_buf, core_str_from_cstr("\nend\n"));
        check_refused(test, core_buf_str(&build_buf), (want_refusal){RELPLAN_BAD_NUMBER, 2u, bad_values[idx]});
    }
}

static void t_a_figure_needs_its_place(ctest_t *test) {
    check_refused(test, row_text("errors=a good"), (want_refusal){RELPLAN_OUT_OF_PLACE, 2u, "errors=a"});
    check_refused(test, row_text("good max=2"), (want_refusal){RELPLAN_OUT_OF_PLACE, 2u, "max=2"});
}

static void t_four_figures_and_not_five(ctest_t *test) {
    CHECK(test, relplan_read(row_text("good errors=a errors=b errors=c errors=d"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].figure_count, 4u);
    check_refused(test, row_text("good errors=a errors=b errors=c errors=d errors=e"),
                  (want_refusal){RELPLAN_TOO_MANY, 2u, "errors=e"});
    check_refused(test, row_text("good errors=A"), (want_refusal){RELPLAN_BAD_NAME, 2u, "errors=A"});
    check_refused(test, row_text("good errors="), (want_refusal){RELPLAN_BAD_NAME, 2u, "errors="});
    check_refused(test, row_text("good errors=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"),
                  (want_refusal){RELPLAN_BAD_NAME, 2u, "errors=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"});
    CHECK(test, relplan_read(row_text("good errors=aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].figures[0].name.len, 32u);
}

static void t_a_word_twice_is_refused(ctest_t *test) {
    check_refused(test, row_text("wait 1d wait 2d"), (want_refusal){RELPLAN_TWICE, 2u, "wait"});
    check_refused(test, row_text("good good"), (want_refusal){RELPLAN_TWICE, 2u, "good"});
    check_refused(test, row_text("yes yes"), (want_refusal){RELPLAN_TWICE, 2u, "yes"});
    check_refused(test, row_text("answers 1 answers 2"), (want_refusal){RELPLAN_TWICE, 2u, "answers"});
    check_refused(test, row_text("good errors=a max=1.5 max=1.5"), (want_refusal){RELPLAN_TWICE, 2u, "max=1.5"});
    check_refused(test, row_text("good errors=a cases=30 cases=30"), (want_refusal){RELPLAN_TWICE, 2u, "cases=30"});
    check_refused(test, row_text("good errors=a errors=a"), (want_refusal){RELPLAN_TWICE, 2u, "errors=a"});
}

static void t_the_words_may_come_in_any_order(ctest_t *test) {
    check_written_body(test, row_text("yes good answers 5 wait 1h"),
                       "step share 10% wait 1h answers 5 good yes\n");
}

static void t_a_line_that_stops_early_is_refused(ctest_t *test) {
    check_refused(test, make_plan_text("step\n"), (want_refusal){RELPLAN_MISSING, 2u, ""});
    check_refused(test, make_plan_text("step share\n"), (want_refusal){RELPLAN_MISSING, 2u, ""});
    check_refused(test, row_text("wait"), (want_refusal){RELPLAN_MISSING, 2u, ""});
    check_refused(test, row_text("answers"), (want_refusal){RELPLAN_MISSING, 2u, ""});
}

static void t_an_unknown_word_is_refused(ctest_t *test) {
    check_refused(test, make_plan_text("stop\n"), (want_refusal){RELPLAN_UNKNOWN_WORD, 2u, "stop"});
    check_refused(test, make_plan_text("step half\n"), (want_refusal){RELPLAN_UNKNOWN_WORD, 2u, "half"});
    check_refused(test, row_text("now"), (want_refusal){RELPLAN_UNKNOWN_WORD, 2u, "now"});
    check_refused(test, row_text("good most=2"), (want_refusal){RELPLAN_UNKNOWN_WORD, 2u, "most=2"});
}

static void t_answers_have_borders(ctest_t *test) {
    CHECK(test, relplan_read(row_text("answers 4294967295"), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.steps[0].answers, 4294967295u);
    check_refused(test, row_text("answers 0"), (want_refusal){RELPLAN_BAD_NUMBER, 2u, "0"});
    check_refused(test, row_text("answers 4294967296"), (want_refusal){RELPLAN_BAD_NUMBER, 2u, "4294967296"});
}

static void t_spaces_and_bytes_nobody_sees_are_refused(ctest_t *test) {
    check_refused(test, make_plan_text(" step share 10%\n"), (want_refusal){RELPLAN_BAD_SPACE, 2u, ""});
    check_refused(test, make_plan_text("step  share 10%\n"), (want_refusal){RELPLAN_BAD_SPACE, 2u, ""});
    check_refused(test, make_plan_text("step share 10% \n"), (want_refusal){RELPLAN_BAD_SPACE, 2u, ""});
    check_refused(test, make_plan_text("\n"), (want_refusal){RELPLAN_BAD_SPACE, 2u, ""});
    check_refused(test, make_plan_text("step\tshare\n"), (want_refusal){RELPLAN_BAD_BYTE, 2u, ""});
    check_refused(test, make_plan_text("step \xC3\xA9\n"), (want_refusal){RELPLAN_BAD_BYTE, 2u, ""});
}

static void t_a_text_that_was_cut_is_refused(ctest_t *test) {
    core_str_t example = core_str_from_cstr(RELPLAN_EXAMPLE);
    check_refused(test, (core_str_t){example.ptr, example.len - 1u}, (want_refusal){RELPLAN_CUT, 9u, ""});
    check_refused(test, (core_str_t){example.ptr, example.len - 4u}, (want_refusal){RELPLAN_CUT, 9u, ""});
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, example);
    core_buf_put_char(&build_buf, '\n');
    check_refused(test, core_buf_str(&build_buf), (want_refusal){RELPLAN_AFTER_END, 9u, ""});
    check_refused(test, core_str_from_cstr(""), (want_refusal){RELPLAN_BAD_SIZE, 0u, ""});
    check_refused(test, core_str_from_cstr("relplan 1\n"), (want_refusal){RELPLAN_CUT, 2u, ""});
    check_refused(test, core_str_from_cstr("relplan 2\nend\n"), (want_refusal){RELPLAN_BAD_VERSION, 1u, "relplan 2"});
    check_refused(test, make_plan_text(""), (want_refusal){RELPLAN_EMPTY, 0u, ""});
    CHECK(test, !relplan_read((core_str_t){NULL, 3u}, RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, why.reason, RELPLAN_BAD_ARGUMENT);
    CHECK(test, !relplan_read(example, RELPLAN_FILE, NULL, &why));
    CHECK(test, !relplan_read(example, RELPLAN_FILE, &plan, NULL));
    CHECK(test, !relplan_read(example, (relplan_way)0, &plan, &why));
}

static void build_shares(uint32_t last_percent) {
    (void)core_buf_init(&build_buf, build_room, sizeof build_room);
    core_buf_put_str(&build_buf, core_str_from_cstr("relplan 1\nstep shadow\nstep person\n"));
    for (uint32_t percent = 1u; percent <= last_percent; percent++) {
        core_buf_put_str(&build_buf, core_str_from_cstr("step share "));
        core_buf_put_u64(&build_buf, percent);
        core_buf_put_str(&build_buf, core_str_from_cstr("%\n"));
    }
    core_buf_put_str(&build_buf, core_str_from_cstr("end\n"));
}

static void t_sixteen_steps_and_not_more(ctest_t *test) {
    build_shares(14u);
    CHECK(test, relplan_read(core_buf_str(&build_buf), RELPLAN_FILE, &plan, &why));
    CHECK_EQ_U64(test, plan.count, 16u);
    build_shares(15u);
    check_refused(test, core_buf_str(&build_buf), (want_refusal){RELPLAN_TOO_MANY, 18u, ""});
}

static void check_write_refused(ctest_t *test) {
    (void)core_buf_init(&out_buf, room, sizeof room);
    core_buf_put_str(&out_buf, core_str_from_cstr("before"));
    CHECK(test, !relplan_write(&plan, &out_buf));
    CHECK_EQ_STR(test, core_buf_cstr(&out_buf), "before");
    CHECK(test, !core_buf_overflow(&out_buf));
}

static void reset_example(ctest_t *test) {
    CHECK(test, relplan_read(core_str_from_cstr(RELPLAN_EXAMPLE), RELPLAN_FILE, &plan, &why));
}

static void check_bad_written_names(ctest_t *test) {
    CHECK(test, relplan_read(make_plan_text("step shadow\nstep person\nstep share 10% good errors=a\n"),
                             RELPLAN_FILE, &plan, &why));
    plan.steps[2].figures[0].name = core_str_from_cstr("a ");
    check_write_refused(test);
    CHECK(test, relplan_read(make_plan_text("step shadow\nstep person\nstep share 10% good errors=a\n"),
                             RELPLAN_FILE, &plan, &why));
    plan.steps[2].figures[0].name = core_str_from_cstr("a yes");
    check_write_refused(test);
    CHECK(test, relplan_read(make_plan_text("step shadow\nstep person\nstep share country=826\n"),
                             RELPLAN_FILE, &plan, &why));
    plan.steps[2].property = core_str_from_cstr("10% good errors=a max");
    plan.steps[2].value = 2u;
    check_write_refused(test);
}

static void t_a_plan_filled_by_hand_is_read_back_before_it_counts(ctest_t *test) {
    reset_example(test);
    plan.steps[2].figures[0].name = core_str_from_cstr("a b");
    check_write_refused(test);
    check_bad_written_names(test);
    reset_example(test);
    plan.steps[2].figures[0].name = (core_str_t){NULL, 3u};
    check_write_refused(test);
    reset_example(test);
    plan.steps[0].wait_s = 90u;
    check_write_refused(test);
    reset_example(test);
    plan.steps[2].figures[0].most = 0u;
    check_write_refused(test);
    reset_example(test);
    plan.steps[2].figure_count = 5u;
    check_write_refused(test);
    reset_example(test);
    plan.steps[2].parts = 100u;
    check_write_refused(test);
    reset_example(test);
    plan.way = (relplan_way)0;
    check_write_refused(test);
    reset_example(test);
    plan.steps[0].kind = (relplan_kind)9;
    check_write_refused(test);
}

static void t_a_buffer_that_is_too_small_stays_as_it_was(ctest_t *test) {
    core_str_t example = core_str_from_cstr(RELPLAN_EXAMPLE);
    CHECK(test, relplan_read(example, RELPLAN_FILE, &plan, &why));
    (void)core_buf_init(&out_buf, room, 218u);
    CHECK(test, !relplan_write(&plan, &out_buf));
    CHECK(test, core_buf_len(&out_buf) == 0u && !core_buf_overflow(&out_buf));
    (void)core_buf_init(&out_buf, room, 219u);
    CHECK(test, relplan_write(&plan, &out_buf));
    CHECK_EQ_U64(test, core_buf_len(&out_buf), 218u);
    CHECK(test, !relplan_write(NULL, &out_buf));
    CHECK(test, !relplan_write(&plan, NULL));
}

CTEST_SUITE("relplan_read",
            {"every_row_of_the_example_is_read_and_written_to_the_same_bytes",
             t_every_row_of_the_example_is_read_and_written_to_the_same_bytes},
            {"the_example_gives_these_steps", t_the_example_gives_these_steps},
            {"a_share_has_a_property_or_a_percentage", t_a_share_has_a_property_or_a_percentage},
            {"a_wait_is_minutes_hours_or_days", t_a_wait_is_minutes_hours_or_days},
            {"a_figure_has_usual_numbers", t_a_figure_has_usual_numbers},
            {"a_figure_needs_its_place", t_a_figure_needs_its_place},
            {"four_figures_and_not_five", t_four_figures_and_not_five},
            {"a_word_twice_is_refused", t_a_word_twice_is_refused},
            {"the_words_may_come_in_any_order", t_the_words_may_come_in_any_order},
            {"a_line_that_stops_early_is_refused", t_a_line_that_stops_early_is_refused},
            {"an_unknown_word_is_refused", t_an_unknown_word_is_refused},
            {"answers_have_borders", t_answers_have_borders},
            {"spaces_and_bytes_nobody_sees_are_refused", t_spaces_and_bytes_nobody_sees_are_refused},
            {"a_text_that_was_cut_is_refused", t_a_text_that_was_cut_is_refused},
            {"sixteen_steps_and_not_more", t_sixteen_steps_and_not_more},
            {"a_plan_filled_by_hand_is_read_back_before_it_counts",
             t_a_plan_filled_by_hand_is_read_back_before_it_counts},
            {"a_buffer_that_is_too_small_stays_as_it_was", t_a_buffer_that_is_too_small_stays_as_it_was})
