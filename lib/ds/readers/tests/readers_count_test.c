#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/readers/readers.h"
#include "lib/ds/readers/tests/readers_kit.h"

static readers_answer g_answer;
static readers_answer g_again;
static const readers_answer g_nothing;

static void design(ctest_t *test, uint32_t modules, const char *told) {
    readers_who author = readers_kit_author();
    CHECK_EQ_U64(test, readers_of_design(&author, modules, &g_answer), READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.rc, READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.class, READERS_NO_CLASS);
    CHECK_EQ_U64(test, g_answer.wanted, g_answer.count);
    CHECK_EQ_STR(test, readers_kit_told(&g_answer), told);
}

static void change(ctest_t *test, const readers_change *facts, const char *told) {
    CHECK_EQ_U64(test, readers_of_change(facts, &g_answer), READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.rc, READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.wanted, g_answer.count);
    CHECK_EQ_STR(test, readers_kit_told(&g_answer), told);
}

static void plain_change(ctest_t *test, uint32_t modules, const char *told) {
    readers_change facts = readers_kit_change(modules);
    change(test, &facts, told);
    CHECK_EQ_U64(test, g_answer.class, READERS_CLASS_1);
}

static void split(ctest_t *test, readers_rc result, readers_class class, uint32_t wanted) {
    CHECK_EQ_U64(test, result, READERS_SPLIT);
    CHECK_EQ_U64(test, g_answer.rc, READERS_SPLIT);
    CHECK_EQ_U64(test, g_answer.class, class);
    CHECK_EQ_U64(test, g_answer.wanted, wanted);
    CHECK_EQ_U64(test, g_answer.count, 0);
    CHECK_EQ_MEM(test, g_answer.tasks, sizeof g_answer.tasks, g_nothing.tasks, sizeof g_nothing.tasks);
}

static void t_nine_modules_of_a_design_need_two_critics_and_one_who_follows(ctest_t *test) {
    design(test, 9, "critic 0+5, critic 5+4, examples 0+9");
    CHECK_EQ_U64(test, g_answer.wanted, 3);
}

static void t_a_design_of_1_8_and_64_modules(ctest_t *test) {
    design(test, 0, "critic 0+1, examples 0+1");
    design(test, 1, "critic 0+1, examples 0+1");
    design(test, 8, "critic 0+8, examples 0+8");
    design(test, 64,
           "critic 0+8, critic 8+8, critic 16+8, critic 24+8, critic 32+8, critic 40+8, critic 48+8, critic 56+8, "
           "examples 0+64");
}

static void t_four_modules_of_code_need_two_readers_and_one_for_the_whole(ctest_t *test) {
    plain_change(test, 4, "part 0+2, part 2+2, whole 0+4");
    CHECK_EQ_U64(test, g_answer.wanted, 3);
}

static void t_a_change_of_1_3_and_40_modules(ctest_t *test) {
    readers_change facts = readers_kit_change(0);
    plain_change(test, 0, "both 0+1");
    plain_change(test, 1, "both 0+1");
    plain_change(test, 2, "part 0+2, whole 0+2");
    plain_change(test, 3, "part 0+3, whole 0+3");
    plain_change(test, 40,
                 "part 0+3, part 3+3, part 6+3, part 9+3, part 12+3, part 15+3, part 18+3, part 21+3, part 24+3, part 27+3, "
                 "part 30+3, part 33+3, part 36+2, part 38+2, whole 0+40");
    facts.code_modules = 4;
    change(test, &facts, "part 0+2, part 2+2, whole 0+4 other");
}

static void t_too_many_readers_mean_split(ctest_t *test) {
    readers_change facts = readers_kit_change(45);
    CHECK_EQ_U64(test, readers_of_change(&facts, &g_answer), READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.count, READERS_TASKS_MOST);
    facts.modules = 46;
    split(test, readers_of_change(&facts, &g_answer), READERS_CLASS_1, 17);
    facts.modules = UINT32_MAX;
    split(test, readers_of_change(&facts, &g_answer), READERS_CLASS_1, 1431655766);
}

static void t_an_owner_takes_one_of_the_sixteen_places(ctest_t *test) {
    readers_change facts = readers_kit_change(42);
    facts.guards = READERS_GUARDS_LOOSER;
    CHECK_EQ_U64(test, readers_of_change(&facts, &g_answer), READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.count, READERS_TASKS_MOST);
    CHECK_EQ_U64(test, g_answer.tasks[READERS_TASKS_MOST - 1].role, READERS_OWNER);
    CHECK_EQ_U64(test, g_answer.tasks[READERS_TASKS_MOST - 1].count, 42);
    facts.modules = 43;
    split(test, readers_of_change(&facts, &g_answer), READERS_CLASS_3, 17);
}

static void t_a_design_may_be_too_large_as_well(ctest_t *test) {
    readers_who author = readers_kit_author();
    CHECK_EQ_U64(test, readers_of_design(&author, 120, &g_answer), READERS_LISTED);
    CHECK_EQ_U64(test, g_answer.count, READERS_TASKS_MOST);
    split(test, readers_of_design(&author, 121, &g_answer), READERS_NO_CLASS, 17);
    split(test, readers_of_design(&author, UINT32_MAX, &g_answer), READERS_NO_CLASS, 536870913);
}

static void t_the_same_facts_give_the_same_bytes(ctest_t *test) {
    readers_change facts = readers_kit_change(4);
    facts.guards = READERS_GUARDS_LOOSER;
    memset(&g_answer, 0x00, sizeof g_answer);
    memset(&g_again, 0xA5, sizeof g_again);
    (void)readers_of_change(&facts, &g_answer);
    (void)readers_of_change(&facts, &g_again);
    CHECK_EQ_MEM(test, &g_answer, sizeof g_answer, &g_again, sizeof g_again);
    facts.modules = 46;
    memset(&g_again, 0xA5, sizeof g_again);
    (void)readers_of_change(&facts, &g_answer);
    (void)readers_of_change(&facts, &g_again);
    CHECK_EQ_MEM(test, &g_answer, sizeof g_answer, &g_again, sizeof g_again);
}

CTEST_SUITE("readers_count",
            {"nine_modules_of_a_design_need_two_critics_and_one_who_follows",
             t_nine_modules_of_a_design_need_two_critics_and_one_who_follows},
            {"a_design_of_1_8_and_64_modules", t_a_design_of_1_8_and_64_modules},
            {"four_modules_of_code_need_two_readers_and_one_for_the_whole",
             t_four_modules_of_code_need_two_readers_and_one_for_the_whole},
            {"a_change_of_1_3_and_40_modules", t_a_change_of_1_3_and_40_modules},
            {"too_many_readers_mean_split", t_too_many_readers_mean_split},
            {"an_owner_takes_one_of_the_sixteen_places", t_an_owner_takes_one_of_the_sixteen_places},
            {"a_design_may_be_too_large_as_well", t_a_design_may_be_too_large_as_well},
            {"the_same_facts_give_the_same_bytes", t_the_same_facts_give_the_same_bytes})
