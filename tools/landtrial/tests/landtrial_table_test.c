#include <string.h>

#include "ctest/ctest.h"
#include "tools/landtrial/tests/landtrial_kit.h"

enum { LABEL = 50, NONES = 57 };

static char g_first[LANDTRIAL_TEXT];

static landtrial_case flaky(void) {
    landtrial_case tried = landtrial_kit_calm();
    tried.name = "flaky";
    tried.changes = 60;
    tried.changes_an_hour = 30;
    tried.checks = 600;
    tried.unsteady_reds = 3;
    tried.unsteady_runs = 19;
    return tried;
}

static landtrial_case hopeless(void) {
    landtrial_case tried = landtrial_kit_calm();
    tried.name = "hopeless";
    tried.checks = 600;
    tried.breaks_permille = 990;
    return tried;
}

static void trust_one_red(landblame_seen *seen) {
    if (seen->reds > 0 && !seen->green) *seen = (landblame_seen){.reds = LANDBLAME_MOST_REDS, .red_machines = 2};
}

static landblame_answer one_red_is_proof(const landblame_question *question) {
    landblame_question surer = *question;
    for (uint32_t step = 0; step < surer.count; step++) trust_one_red(&surer.steps[step]);
    trust_one_red(&surer.alone);
    return landblame_next(&surer);
}

static void t_a_worse_rule_is_not_reached(ctest_t *test) {
    const landtrial_case tried = flaky();
    landtrial_request request = landtrial_kit_request(&tried, 1);
    CHECK(test, landtrial_kit_write(&request));
    CHECK(test, strstr(landtrial_kit_last_line(), "wrong blame") == NULL);
    request.blame = one_red_is_proof;
    CHECK(test, landtrial_kit_write(&request));
    CHECK(test, strncmp(landtrial_kit_last_line(), "not reached: flaky: ", strlen("not reached: flaky: ")) == 0);
    CHECK(test, strstr(landtrial_kit_last_line(), "wrong blame") != NULL);
}

static landblame_answer nobody(const landblame_question *question) {
    (void)question;
    return (landblame_answer){.kind = LANDBLAME_UNSTEADY};
}

static void t_a_rule_that_blames_nobody_lands_wrongly(ctest_t *test) {
    landtrial_case tried = landtrial_kit_calm();
    landtrial_request request = landtrial_kit_request(&tried, 1);
    const landtrial_sum *order = &landtrial_kit_room.rules[LANDTRIAL_ORDER];
    tried.checks = 600;
    tried.breaks_permille = 200;
    request.blame = nobody;
    CHECK(test, landtrial_kit_write(&request));
    CHECK(test, strstr(landtrial_kit_last_line(), "not reached: calm: wrongly landed") != NULL);
    CHECK(test, order->all[LANDTRIAL_WRONGLY_LANDED_WORST] > 0);
    CHECK(test, order->all[LANDTRIAL_WRONGLY_LANDED_WORST] < order->all[LANDTRIAL_WRONGLY_LANDED]);
}

static void t_a_calm_case_is_reached(ctest_t *test) {
    const landtrial_case tried = landtrial_kit_calm();
    const landtrial_request request = landtrial_kit_request(&tried, 1);
    CHECK(test, landtrial_kit_write(&request));
    CHECK_EQ_STR(test, landtrial_kit_last_line(), "reached\n");
    CHECK(test, strstr(landtrial_kit_text, "; all conditions hold\n") != NULL);
}

static bool has_none(const char *label) {
    const char *row = strstr(landtrial_kit_text, label);
    return row != NULL && strncmp(row + 1 + LABEL, "none         none         none         none         none\n", NONES) == 0;
}

static void t_a_case_without_a_landing_prints_none(ctest_t *test) {
    const landtrial_case tried = hopeless();
    const landtrial_request request = landtrial_kit_request(&tried, 1);
    CHECK(test, landtrial_kit_write(&request));
    CHECK(test, has_none("\nwait, median, minutes "));
    CHECK(test, has_none("\nbuilds for each landing "));
    CHECK_EQ_STR(test, landtrial_kit_last_line(), "not reached: hopeless: nothing landed or changes left over\n");
}

static void t_every_failed_case_is_named_but_not_one_that_is_only_shown(ctest_t *test) {
    landtrial_case cases[] = {hopeless(), landtrial_kit_calm(), hopeless(), hopeless()};
    const landtrial_request request = landtrial_kit_request(cases, 4);
    cases[2].name = "shown";
    cases[2].is_only_shown = true;
    cases[3].name = "last";
    CHECK(test, landtrial_kit_write(&request));
    CHECK(test, strstr(landtrial_kit_text, "shown (only shown, no condition): ") != NULL);
    CHECK_EQ_STR(test, landtrial_kit_last_line(),
                 "not reached: hopeless: nothing landed or changes left over; last: nothing landed or changes left over\n");
}

static void t_the_same_seed_prints_the_same_bytes(ctest_t *test) {
    const landtrial_case tried = flaky();
    landtrial_request request = landtrial_kit_request(&tried, 1);
    CHECK(test, landtrial_kit_write(&request));
    memcpy(g_first, landtrial_kit_text, sizeof g_first);
    request.first_seed = 5;
    CHECK(test, landtrial_kit_write(&request));
    CHECK(test, strcmp(g_first, landtrial_kit_text) != 0);
    request.first_seed = 1;
    CHECK(test, landtrial_kit_write(&request));
    CHECK_EQ_STR(test, landtrial_kit_text, g_first);
}

static void t_what_does_not_fit_is_refused(ctest_t *test) {
    const landtrial_case tried = landtrial_kit_calm();
    landtrial_request request = landtrial_kit_request(&tried, 1);
    core_buf_t text;
    CHECK(test, core_buf_init(&text, landtrial_kit_text, 100));
    CHECK(test, !landtrial_write(&landtrial_kit_room, &request, &text));
    request.seeds = 0;
    CHECK(test, !landtrial_kit_write(&request));
    request = landtrial_kit_request(&tried, LANDTRIAL_CASES + 1);
    CHECK(test, !landtrial_kit_write(&request));
}

CTEST_SUITE("landtrial_table",
            {"a_worse_rule_is_not_reached", t_a_worse_rule_is_not_reached},
            {"a_rule_that_blames_nobody_lands_wrongly", t_a_rule_that_blames_nobody_lands_wrongly},
            {"a_calm_case_is_reached", t_a_calm_case_is_reached},
            {"a_case_without_a_landing_prints_none", t_a_case_without_a_landing_prints_none},
            {"every_failed_case_is_named_but_not_one_that_is_only_shown", t_every_failed_case_is_named_but_not_one_that_is_only_shown},
            {"the_same_seed_prints_the_same_bytes", t_the_same_seed_prints_the_same_bytes},
            {"what_does_not_fit_is_refused", t_what_does_not_fit_is_refused})
