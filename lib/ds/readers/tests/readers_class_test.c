#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/readers/readers.h"
#include "lib/ds/readers/tests/readers_kit.h"

enum { OUTSIDE_WORD = 7, OUTSIDE_GUARDS = 9 };

static readers_answer g_answer;

static readers_class class_of(const readers_change *facts) {
    (void)readers_of_change(facts, &g_answer);
    return g_answer.class;
}

static readers_class with_word(uint32_t which, readers_word word, readers_word behaviour) {
    readers_change facts = readers_kit_change(1);
    facts.behaviour = behaviour;
    *readers_kit_word(&facts, which) = word;
    return class_of(&facts);
}

static readers_class with_guards(readers_guards guards) {
    readers_change facts = readers_kit_change(1);
    facts.guards = guards;
    return class_of(&facts);
}

static void tells(ctest_t *test, const readers_change *facts, readers_class class, const char *told) {
    CHECK_EQ_U64(test, class_of(facts), class);
    CHECK_EQ_STR(test, readers_kit_told(&g_answer), told);
}

static void t_each_fact_has_its_class(ctest_t *test) {
    readers_change facts = readers_kit_change(1);
    CHECK_EQ_U64(test, class_of(&facts), READERS_CLASS_1);
    facts.code_modules = 2;
    CHECK_EQ_U64(test, class_of(&facts), READERS_CLASS_2);
    for (uint32_t which = 0; which < READERS_KIT_WORDS; which++) {
        readers_class class = which < READERS_KIT_PLAIN ? READERS_CLASS_2 : READERS_CLASS_3;
        CHECK_EQ_U64(test, with_word(which, READERS_YES, READERS_NO), class);
    }
    CHECK_EQ_U64(test, with_guards(READERS_GUARDS_EQUAL), READERS_CLASS_1);
    CHECK_EQ_U64(test, with_guards(READERS_GUARDS_TIGHTER), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_guards(READERS_GUARDS_LOOSER), READERS_CLASS_3);
}

static void t_unknown_is_one_class_higher(ctest_t *test) {
    CHECK_EQ_U64(test, with_word(0, READERS_UNKNOWN, READERS_NO), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_word(1, READERS_UNKNOWN, READERS_NO), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_word(2, READERS_UNKNOWN, READERS_NO), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_word(3, READERS_UNKNOWN, READERS_NO), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_word(4, READERS_UNKNOWN, READERS_NO), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_word(5, READERS_UNKNOWN, READERS_NO), READERS_CLASS_2);
    CHECK_EQ_U64(test, with_word(3, READERS_UNKNOWN, READERS_YES), READERS_CLASS_3);
    CHECK_EQ_U64(test, with_word(4, READERS_UNKNOWN, READERS_YES), READERS_CLASS_3);
    CHECK_EQ_U64(test, with_word(5, READERS_UNKNOWN, READERS_YES), READERS_CLASS_3);
    CHECK_EQ_U64(test, with_guards(READERS_GUARDS_UNKNOWN), READERS_CLASS_3);
}

static void t_two_unknown_facts_lift_once(ctest_t *test) {
    readers_change facts = readers_kit_change(1);
    CHECK_EQ_U64(test, with_word(1, READERS_YES, READERS_UNKNOWN), READERS_CLASS_2);
    facts.money = READERS_UNKNOWN;
    facts.deleting = READERS_UNKNOWN;
    CHECK_EQ_U64(test, class_of(&facts), READERS_CLASS_2);
}

static void t_a_value_outside_of_its_list_is_unknown(ctest_t *test) {
    for (uint32_t which = 0; which < READERS_KIT_WORDS; which++) {
        CHECK_EQ_U64(test, with_word(which, (readers_word)OUTSIDE_WORD, READERS_NO), READERS_CLASS_2);
    }
    CHECK_EQ_U64(test, with_guards((readers_guards)OUTSIDE_GUARDS), READERS_CLASS_3);
}

static void t_nothing_known_is_the_strict_side(ctest_t *test) {
    readers_change facts = {.author = {.number = READERS_KIT_AUTHOR}};
    tells(test, &facts, READERS_CLASS_3, "both 0+1 other, owner 0+1");
}

static void t_the_second_class_wants_another_model_once(ctest_t *test) {
    readers_change facts = readers_kit_change(4);
    facts.behaviour = READERS_YES;
    tells(test, &facts, READERS_CLASS_2, "part 0+2, part 2+2, whole 0+4 other");
    facts.modules = 1;
    tells(test, &facts, READERS_CLASS_2, "both 0+1 other");
}

static void t_a_removed_check_comes_to_an_owner(ctest_t *test) {
    readers_change facts = readers_kit_change(1);
    facts.guards = READERS_GUARDS_LOOSER;
    tells(test, &facts, READERS_CLASS_3, "both 0+1 other, owner 0+1");
    facts.modules = 4;
    tells(test, &facts, READERS_CLASS_3, "part 0+2, part 2+2, whole 0+4 other, owner 0+4");
}

CTEST_SUITE("readers_class",
            {"each_fact_has_its_class", t_each_fact_has_its_class},
            {"unknown_is_one_class_higher", t_unknown_is_one_class_higher},
            {"two_unknown_facts_lift_once", t_two_unknown_facts_lift_once},
            {"a_value_outside_of_its_list_is_unknown", t_a_value_outside_of_its_list_is_unknown},
            {"nothing_known_is_the_strict_side", t_nothing_known_is_the_strict_side},
            {"the_second_class_wants_another_model_once", t_the_second_class_wants_another_model_once},
            {"a_removed_check_comes_to_an_owner", t_a_removed_check_comes_to_an_owner})
