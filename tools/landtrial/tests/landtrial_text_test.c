#include <string.h>

#include "ctest/ctest.h"
#include "tools/landtrial/tests/landtrial_kit.h"

enum { SEEDS = 2, THOUSAND = 1000, STEP = 137, GUILTY = 146, OVERLAP = 620, LEAST_BLAME = 4, COMPARED = 2 };

static const char expected[] =
    "planted (only shown, no condition): 7.50% of the changes are guilty, 31.20% of the pairs overlap\n"
    "                                                  one, same    one, other   8, same      8, other     the order\n"
    "wrong blame                                       2068.50      2137.00      2.00         2274.00      2342.50\n"
    "wrong blame, worst seed                           5137         5274         5411         5548         5685\n"
    "wrongly landed                                    3068.50      3137.00      3205.50      3274.00      3342.50\n"
    "wrongly landed, worst seed                        7137         7274         7411         7548         7685\n"
    "landed, makes a check red now and then            4068.50      4137.00      4205.50      4274.00      4342.50\n"
    "wait, median, minutes                             76.14        77.28        78.43        79.57        80.71\n"
    "wait, 90th of 100, minutes                        84.48        85.62        86.76        87.90        89.04\n"
    "wait, longest, minutes                            92.81        93.95        95.09        96.23        97.38\n"
    "sent back                                         6068.50      6137.00      6205.50      6274.00      6342.50\n"
    "left over at the end                              6568.50      6637.00      6705.50      6774.00      6842.50\n"
    "build work for each landing, minutes              0.11         0.10         0.10         0.10         0.09\n"
    "builds for each landing                           7.08         6.72         6.39         6.10         5.84\n"
    "runs of single checks                             8068.50      8137.00      8205.50      8274.00      8342.50\n"
    "waited for a red main they do not touch, minutes  142.81       143.95       145.09       146.23       147.38\n"
    "compared with: batches of 8, repeats on the same machine; failed: wrongly landed, wrong blame, 90th wait, nothing landed or changes left over\n"
    "\n";

static landtrial_sum g_rules[LANDTRIAL_RULES];
static char g_text[LANDTRIAL_TEXT];

static uint32_t put_case(ctest_t *test, const landtrial_case *tried, const landtrial_sum *rules) {
    core_buf_t text;
    CHECK(test, core_buf_init(&text, g_text, sizeof g_text));
    return landtrial_put_case(&text, tried, rules, SEEDS);
}

static void set_different_numbers(void) {
    for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) {
        uint64_t *all = g_rules[rule].all;
        for (uint32_t measure = 0; measure < LANDTRIAL_MEASURES; measure++) all[measure] = (measure + 1u) * THOUSAND + (rule + 1u) * STEP;
        all[LANDTRIAL_WORLDS_WITHOUT_LANDING] = 0;
        all[LANDTRIAL_GUILTY_PERMILLE] = GUILTY + rule;
        all[LANDTRIAL_OVERLAP_PERMILLE] = OVERLAP + rule;
    }
    g_rules[COMPARED].all[LANDTRIAL_WRONG_BLAME] = LEAST_BLAME;
}

static void t_every_cell_shows_its_own_number_in_its_own_unit(ctest_t *test) {
    const landtrial_case tried = {.name = "planted", .is_only_shown = true};
    set_different_numbers();
    CHECK_EQ_U64(test, put_case(test, &tried, g_rules), LANDTRIAL_FAILS_LANDED | LANDTRIAL_FAILS_BLAME | LANDTRIAL_FAILS_WAIT | LANDTRIAL_FAILS_END);
    CHECK_EQ_STR(test, g_text, expected);
}

static void set_good(void) {
    for (uint32_t rule = 0; rule < LANDTRIAL_RULES; rule++) {
        g_rules[rule] = (landtrial_sum){.all = {[LANDTRIAL_CHANGES] = 200, [LANDTRIAL_LANDED] = 100, [LANDTRIAL_WRONG_BLAME] = 1,
                                                [LANDTRIAL_90TH_S] = 600, [LANDTRIAL_BUILD_WORK_S] = 400}};
    }
}

static void t_each_failed_condition_has_its_own_words(ctest_t *test) {
    static const struct { landtrial_measure measure; const char *end; } wrongs[] = {
        {LANDTRIAL_WRONGLY_LANDED, "; failed: wrongly landed\n\n"}, {LANDTRIAL_WRONG_BLAME, "; failed: wrong blame\n\n"},
        {LANDTRIAL_90TH_S, "; failed: 90th wait\n\n"}, {LANDTRIAL_BUILD_WORK_S, "; failed: build work\n\n"},
        {LANDTRIAL_LEFT_OVER, "; failed: nothing landed or changes left over\n\n"}};
    const landtrial_case tried = {.name = "planted"};
    for (uint32_t index = 0; index < sizeof wrongs / sizeof wrongs[0]; index++) {
        set_good();
        g_rules[LANDTRIAL_ORDER].all[wrongs[index].measure] += THOUSAND;
        CHECK(test, put_case(test, &tried, g_rules) != 0);
        CHECK_EQ_STR(test, strstr(g_text, "; failed: "), wrongs[index].end);
    }
}

static void t_the_rule_that_was_compared_with_is_named(ctest_t *test) {
    static const char *const ends[LANDTRIAL_SIMPLE_RULES] = {
        "compared with: one after another, repeats on the same machine; all conditions hold\n\n",
        "compared with: one after another, repeats on another machine; all conditions hold\n\n",
        "compared with: batches of 8, repeats on the same machine; all conditions hold\n\n",
        "compared with: batches of 8, repeats on another machine; all conditions hold\n\n"};
    const landtrial_case tried = {.name = "planted"};
    for (uint32_t rule = 0; rule < LANDTRIAL_SIMPLE_RULES; rule++) {
        set_good();
        g_rules[rule].all[LANDTRIAL_WRONG_BLAME] = 0;
        CHECK_EQ_U64(test, put_case(test, &tried, g_rules), 0);
        CHECK_EQ_STR(test, strstr(g_text, "compared with: "), ends[rule]);
    }
}

static void t_the_program_prints_the_table_of_its_own_sums(ctest_t *test) {
    const landtrial_case tried = landtrial_kit_calm();
    const landtrial_request request = landtrial_kit_request(&tried, 1);
    CHECK(test, landtrial_kit_write(&request));
    CHECK_EQ_U64(test, put_case(test, &tried, landtrial_kit_room.rules), landtrial_kit_room.failures[0]);
    CHECK(test, strncmp(landtrial_kit_text, g_text, strlen(g_text)) == 0);
}

CTEST_SUITE("landtrial_text",
            {"every_cell_shows_its_own_number_in_its_own_unit", t_every_cell_shows_its_own_number_in_its_own_unit},
            {"each_failed_condition_has_its_own_words", t_each_failed_condition_has_its_own_words},
            {"the_rule_that_was_compared_with_is_named", t_the_rule_that_was_compared_with_is_named},
            {"the_program_prints_the_table_of_its_own_sums", t_the_program_prints_the_table_of_its_own_sums})
