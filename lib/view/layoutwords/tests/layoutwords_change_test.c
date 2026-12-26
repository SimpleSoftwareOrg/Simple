#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layoutwords/tests/layoutwords_kit.h"

enum { SOMEBODY_ELSE = 8, WRONG_BASE = 9 };

static const char standard_words[] =
    "Nothing was changed. This is the standard of everybody. Write your lines as a proposal; an owner accepts it with a press.\n";
static const char foreign_words[] = "Nothing was changed. This screen belongs to somebody else. You can change only the screen of the person who "
                                    "asks; for others write your lines as a proposal.\n";
static const char nine_lines[] =
    "side left fold;side left fold;side left fold;side left fold;side left fold;side left fold;side left fold;side left fold;side left fold";

static void begin(ctest_t *test, const char *layout) {
    CHECK_EQ_I64(test, layoutwords_kit_begin(layout), LAYOUT_OK);
    layoutwords_kit_remember();
}

static void t_three_lines_one_undo(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask("add cost side left;close log;side left 320"), LAYOUTWORDS_CHANGED);
    CHECK(test, layoutwords_kit_result()->step);
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 2);
    CHECK_EQ_STR(test, layoutwords_kit_text(), "left(320:tabs(runs,cost*));row(600:tabs(alarms),400:tabs(machines))");
    CHECK_EQ_I64(test, layoutwords_kit_press("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, layoutwords_kit_text(), layoutwords_kit_layout);
    CHECK_EQ_U64(test, layoutwords_kit_screen()->history->revision, 3);
    CHECK_EQ_I64(test, layoutwords_kit_press("undo"), LAYOUT_NO_STEP);
}

static void t_the_second_line_is_wrong(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask("add cost side left;move costs side right;close log"), LAYOUTWORDS_BAD_LINE);
    CHECK_EQ_U64(test, layoutwords_kit_result()->line, 2);
    CHECK_EQ_I64(test, layoutwords_kit_result()->reason, LAYOUT_UNKNOWN);
    CHECK_EQ_U64(test, layoutwords_kit_result()->count, 0);
    CHECK(test, layoutwords_kit_is_as_remembered());
    CHECK(test, strstr(layoutwords_kit_answer(), "Line 2 was refused") != NULL);
    CHECK(test, layoutwords_kit_says(layoutwords_kit_answer(), "closed: cost \"Cost\", queue \"Queue\", left \"Left\""));
    CHECK_EQ_STR(test, layoutwords_kit_note(), "no note");
}

static void t_a_panel_that_is_not_ready_is_refused(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask("close log;add weather"), LAYOUTWORDS_NO_PANEL);
    CHECK_EQ_U64(test, layoutwords_kit_result()->line, 2);
    CHECK(test, layoutwords_kit_is_as_remembered());
    CHECK(test, layoutwords_kit_says(layoutwords_kit_answer(), "Nothing was changed. Line 2 was refused: there is no panel with this name."));
}

static void check_old(ctest_t *test, uint32_t base) {
    memset(layoutwords_kit_room(), 0, sizeof *layoutwords_kit_room());
    CHECK_EQ_I64(test, layoutwords_kit_ask_from(base, "add cost"), LAYOUTWORDS_OLD);
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 2);
    CHECK(test, layoutwords_kit_is_as_remembered());
    CHECK_EQ_STR(test, layoutwords_kit_answer(),
                 "Nothing was changed. The screen is newer than the one you saw.\nrevision 2\n"
                 "layout left(280:tabs(runs));row(600:tabs(alarms),400:tabs(machines))\n"
                 "open: runs \"Runs\", alarms \"Alarms\", machines \"Machines\"\n"
                 "closed: log \"Log\", cost \"Cost\", queue \"Queue\", left \"Left\"\n");
}

static void t_an_old_revision_gets_the_present_text(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask("close log"), LAYOUTWORDS_CHANGED);
    layoutwords_kit_remember();
    check_old(test, 1);
    check_old(test, 3);
}

static void check_no_right(ctest_t *test, layoutwords_rc refusal, const char *words) {
    CHECK_EQ_I64(test, layoutwords_kit_ask("close log"), refusal);
    CHECK_EQ_I64(test, layoutwords_kit_ask_from(WRONG_BASE, nine_lines), refusal);
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 0);
    CHECK_EQ_U64(test, layoutwords_kit_result()->line, 0);
    CHECK_EQ_STR(test, layoutwords_kit_answer(), words);
    CHECK(test, layoutwords_kit_is_as_remembered());
}

static void t_another_screen_and_the_standard_are_refused(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    layoutwords_kit_screen()->owner = 0;
    check_no_right(test, LAYOUTWORDS_STANDARD, standard_words);
    CHECK(test, layoutwords_kit_says(layoutwords_kit_show(), "layout left(280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))"));
    CHECK(test, strstr(layoutwords_kit_show(), standard_words) != NULL);
    layoutwords_kit_screen()->owner = SOMEBODY_ELSE;
    check_no_right(test, LAYOUTWORDS_NOT_YOURS, foreign_words);
    CHECK_EQ_STR(test, layoutwords_kit_show(), foreign_words);
    layoutwords_kit_screen()->owner = LAYOUTWORDS_KIT_OWNER;
    layoutwords_kit_screen()->person = 0;
    check_no_right(test, LAYOUTWORDS_NOT_YOURS, foreign_words);
    CHECK_EQ_STR(test, layoutwords_kit_show(), foreign_words);
}

static void t_a_screen_that_never_began(ctest_t *test) {
    static const char words[] = "Nothing was changed. There is no screen yet.\n";
    CHECK_EQ_I64(test, layoutwords_kit_begin("tabs()"), LAYOUT_EMPTY);
    CHECK_EQ_I64(test, layoutwords_kit_ask_from(0, "add cost"), LAYOUTWORDS_NO_SCREEN);
    CHECK_EQ_I64(test, layoutwords_kit_ask_from(5, "add cost"), LAYOUTWORDS_NO_SCREEN);
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 0);
    CHECK_EQ_STR(test, layoutwords_kit_answer(), words);
    CHECK_EQ_STR(test, layoutwords_kit_show(), words);
    layoutwords_kit_screen()->owner = 0;
    CHECK_EQ_STR(test, layoutwords_kit_show(), words);
}

static void t_one_to_eight_lines(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask(""), LAYOUTWORDS_BAD_COUNT);
    CHECK_EQ_STR(test, layoutwords_kit_answer(), "Nothing was changed. A change has 1 to 8 lines, this one has 0.\n");
    CHECK_EQ_I64(test, layoutwords_kit_ask(nine_lines), LAYOUTWORDS_BAD_COUNT);
    CHECK_EQ_STR(test, layoutwords_kit_answer(), "Nothing was changed. A change has 1 to 8 lines, this one has 9.\n");
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 1);
    CHECK(test, layoutwords_kit_is_as_remembered());
    CHECK_EQ_I64(test,
                 layoutwords_kit_ask("side left 200;side left 201;side left 202;side left 203;side left 204;side left 205;side left 206;"
                                     "side left 207"),
                 LAYOUTWORDS_CHANGED);
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 2);
    CHECK_EQ_STR(test, layoutwords_kit_text(), "left(207:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))");
}

static void t_opening_is_no_step(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask("open log"), LAYOUTWORDS_CHANGED);
    CHECK(test, !layoutwords_kit_result()->step);
    CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 2);
    CHECK_EQ_STR(test, layoutwords_kit_text(), "left(280:tabs(runs));row(600:tabs(alarms,log*),400:tabs(machines))");
    CHECK_EQ_STR(test, layoutwords_kit_answer(),
                 "No panel moved. Sizes, sides or open tabs are different now.\nrevision 2\n"
                 "layout left(280:tabs(runs));row(600:tabs(alarms,log*),400:tabs(machines))\n");
    CHECK_EQ_I64(test, layoutwords_kit_press("undo"), LAYOUT_NO_STEP);
}

static void t_opening_among_other_lines_is_part_of_the_step(ctest_t *test) {
    begin(test, layoutwords_kit_layout);
    CHECK_EQ_I64(test, layoutwords_kit_ask("open log;close machines"), LAYOUTWORDS_CHANGED);
    CHECK(test, layoutwords_kit_result()->step);
    CHECK_EQ_STR(test, layoutwords_kit_text(), "left(280:tabs(runs));tabs(alarms,log*)");
    CHECK_EQ_I64(test, layoutwords_kit_press("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, layoutwords_kit_text(), layoutwords_kit_layout);
}

static void t_nothing_new_is_no_step(ctest_t *test) {
    static const char words[] = "Nothing looks different from before, so there is no new step.\nrevision 1\n"
                                "layout left(280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))\n";
    static const char *const changes[] = {"side left unfold", "open log;open alarms", "close log;add log into alarms 1;open alarms"};
    begin(test, layoutwords_kit_layout);
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK_EQ_I64(test, layoutwords_kit_ask(changes[index]), LAYOUTWORDS_SAME);
        CHECK_EQ_U64(test, layoutwords_kit_result()->revision, 1);
        CHECK(test, !layoutwords_kit_result()->step);
        CHECK(test, layoutwords_kit_is_as_remembered());
        CHECK_EQ_STR(test, layoutwords_kit_answer(), words);
        CHECK_EQ_STR(test, layoutwords_kit_note(), "no note");
    }
}

static void t_the_lines_of_the_ten_sentences(ctest_t *test) {
    static const char *const wishes[][2] = {
        {"add cost side left", "left(280:tabs(runs,cost*));row(600:tabs(alarms,log),400:tabs(machines))"},
        {"close log", "left(280:tabs(runs));row(600:tabs(alarms),400:tabs(machines))"},
        {"side left 200", "left(200:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))"},
        {"side left fold", "left(-280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))"},
        {"move machines bottom alarms", "left(280:tabs(runs));column(500:tabs(alarms,log),500:tabs(machines))"},
        {"share 1 700", "left(280:tabs(runs));row(700:tabs(alarms,log),300:tabs(machines))"},
        {"move log side bottom", "left(280:tabs(runs));bottom(220:tabs(log));row(600:tabs(alarms),400:tabs(machines))"},
        {"tiles alarms;tile log 2", "left(280:tabs(runs));row(600:tiles(1:alarms,2:log),400:tabs(machines))"},
        {"phone alarms 0", "left(280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines));phone(alarms)"},
        {"close log;add queue into alarms 1", "left(280:tabs(runs));row(600:tabs(alarms,queue*),400:tabs(machines))"},
    };
    for (size_t index = 0; index < sizeof wishes / sizeof wishes[0]; index++) {
        begin(test, layoutwords_kit_layout);
        CHECK_EQ_I64(test, layoutwords_kit_ask(wishes[index][0]), LAYOUTWORDS_CHANGED);
        CHECK_EQ_STR(test, layoutwords_kit_text(), wishes[index][1]);
    }
}

CTEST_SUITE("layoutwords_change",
            {"three_lines_one_undo", t_three_lines_one_undo},
            {"the_second_line_is_wrong", t_the_second_line_is_wrong},
            {"a_panel_that_is_not_ready_is_refused", t_a_panel_that_is_not_ready_is_refused},
            {"an_old_revision_gets_the_present_text", t_an_old_revision_gets_the_present_text},
            {"another_screen_and_the_standard_are_refused", t_another_screen_and_the_standard_are_refused},
            {"a_screen_that_never_began", t_a_screen_that_never_began},
            {"one_to_eight_lines", t_one_to_eight_lines},
            {"opening_is_no_step", t_opening_is_no_step},
            {"opening_among_other_lines_is_part_of_the_step", t_opening_among_other_lines_is_part_of_the_step},
            {"nothing_new_is_no_step", t_nothing_new_is_no_step},
            {"the_lines_of_the_ten_sentences", t_the_lines_of_the_ten_sentences})
