#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landask/tests/landask_kit.h"

static landask_kit g_kit;

static landask_field call_answer(void) {
    landask_reply reply = {&g_kit.asked, &g_kit.service, &g_kit.found};
    return landask_answer(&g_kit.given, &reply, &g_kit.translated);
}

static void prepare_red(void) {
    landask_kit_begin(&g_kit);
    landask_kit_make_red(&g_kit);
}

static void check_ending(ctest_t *test, buildask_verdict verdict, landproof_result expected) {
    core_buf_t into;
    landask_kit_begin(&g_kit);
    g_kit.service.verdict = verdict;
    if (verdict == BUILDASK_RED) {
        landask_kit_make_red(&g_kit);
    }
    CHECK_EQ_U64(test, call_answer(), LANDASK_HOLDS);
    CHECK_EQ_U64(test, memcmp(g_kit.translated.asker.bytes, g_kit.question.digest.bytes, BUILDASK_DIGEST_BYTES), 0);
    CHECK(test, core_buf_init(&into, g_kit.build_text, sizeof g_kit.build_text));
    CHECK(test, buildask_answer_write(&into, &g_kit.translated));
    CHECK_EQ_U64(test, landask_kit_judge(&g_kit), expected);
}

static void t_each_ending_has_its_word(ctest_t *test) {
    check_ending(test, BUILDASK_GREEN, LANDPROOF_GREEN);
    check_ending(test, BUILDASK_RED, LANDPROOF_RED);
    check_ending(test, BUILDASK_NOT_PROVEN, LANDPROOF_NOT_PROVEN);
    check_ending(test, BUILDASK_MACHINE_FAULT, LANDPROOF_MACHINE_FAULT);
}

static void t_each_level_has_its_word(ctest_t *test) {
    static const buildask_level levels[] = {BUILDASK_REHEARSAL, BUILDASK_SHARED_MACHINE, BUILDASK_CLEAN_MACHINE};
    static const landproof_result expected[] = {LANDPROOF_LOWER_LEVEL, LANDPROOF_GREEN, LANDPROOF_GREEN};
    for (size_t index = 0; index < sizeof levels / sizeof levels[0]; index++) {
        landask_kit_begin(&g_kit);
        g_kit.service.level = levels[index];
        CHECK_EQ_U64(test, call_answer(), LANDASK_HOLDS);
        CHECK_EQ_U64(test, landask_kit_judge(&g_kit), expected[index]);
    }
}

static void check_not_proven(ctest_t *test, landask_field expected) {
    const buildask_answer *out = &g_kit.translated;
    CHECK_EQ_U64(test, call_answer(), expected);
    CHECK_EQ_U64(test, out->verdict, BUILDASK_NOT_PROVEN);
    CHECK(test, core_str_eq(out->not_covered, core_str_from_cstr(landask_field_text(expected))));
    CHECK_EQ_U64(test, out->required, 0);
    CHECK_EQ_U64(test, out->covered, 0);
    CHECK_EQ_U64(test, out->red, 0);
    CHECK_EQ_U64(test, out->ran, 0);
    CHECK_EQ_U64(test, out->stored, 0);
    CHECK_EQ_U64(test, out->touched, 0);
    CHECK_EQ_U64(test, out->check_count, 0);
    CHECK_EQ_U64(test, out->first_red_ms, 0);
    CHECK_EQ_U64(test, landask_kit_judge(&g_kit), LANDPROOF_NOT_PROVEN);
    CHECK_EQ_U64(test, g_kit.view.reason, BUILDASK_NOTHING_REQUIRED);
}

static void t_another_list_of_targets_is_not_proven(ctest_t *test) {
    prepare_red();
    g_kit.found.target_count++;
    check_not_proven(test, LANDASK_TARGET_COUNT);
    prepare_red();
    g_kit.found.targets.bytes[0] ^= 1u;
    check_not_proven(test, LANDASK_TARGETS);
    prepare_red();
    g_kit.found.required_checks++;
    check_not_proven(test, LANDASK_CHECKS);
    prepare_red();
    g_kit.found.gone_count++;
    check_not_proven(test, LANDASK_GONE_COUNT);
    prepare_red();
    g_kit.found.gone.bytes[0] ^= 1u;
    check_not_proven(test, LANDASK_GONE);
    prepare_red();
    g_kit.found.rules.bytes[0] ^= 1u;
    check_not_proven(test, LANDASK_RULES);
    prepare_red();
    g_kit.found.judge.bytes[0] ^= 1u;
    check_not_proven(test, LANDASK_JUDGE);
    CHECK(test, strcmp(landask_field_text(LANDASK_HOLDS), "") == 0);
    CHECK(test, strcmp(landask_field_text(LANDASK_FIELDS), "") == 0);
}

static void t_the_answer_to_another_question_is_not_proven(ctest_t *test) {
    prepare_red();
    g_kit.service.key.bytes[0] ^= 1u;
    check_not_proven(test, LANDASK_KEY);
    prepare_red();
    g_kit.asked.asker.bytes[0] ^= 1u;
    check_not_proven(test, LANDASK_ASKER);
}

static void t_the_machines_come_back(ctest_t *test) {
    prepare_red();
    CHECK_EQ_U64(test, call_answer(), LANDASK_HOLDS);
    CHECK_EQ_U64(test, g_kit.translated.machine, LANDASK_KIT_MACHINE);
    CHECK_EQ_U64(test, g_kit.translated.reds[0].machine, LANDASK_KIT_MACHINE);
    g_kit.service.machine = 0;
    g_kit.service.red = 2;
    g_kit.service.reds[0].machine = 3;
    g_kit.service.reds[1] = (buildask_red){
        .name = core_str_from_cstr(LANDASK_KIT_OTHER),
        .text = core_str_from_cstr("failed"),
        .machine = 7,
    };
    CHECK_EQ_U64(test, call_answer(), LANDASK_HOLDS);
    CHECK_EQ_U64(test, g_kit.translated.machine, 0);
    CHECK_EQ_U64(test, g_kit.translated.reds[0].machine, 3);
    CHECK_EQ_U64(test, g_kit.translated.reds[1].machine, 7);
}

static void t_one_check_comes_back_and_lands_nothing(ctest_t *test) {
    core_buf_t into;
    landask_kit_begin(&g_kit);
    landask_kit_use_one(&g_kit);
    CHECK(test, core_buf_init(&into, g_kit.build_text, sizeof g_kit.build_text));
    CHECK_EQ_U64(test, landask_question(&into, &g_kit.given, &g_kit.table, &g_kit.asked), LANDASK_FINE);
    landask_kit_make_answer(&g_kit);
    CHECK_EQ_U64(test, call_answer(), LANDASK_HOLDS);
    CHECK_EQ_U64(test, landask_kit_judge(&g_kit), LANDPROOF_GREEN);
    CHECK_EQ_U64(test, landproof_may_land(&g_kit.question, &g_kit.view), false);
}

CTEST_SUITE("landask_answer",
            {"each_ending_has_its_word", t_each_ending_has_its_word},
            {"each_level_has_its_word", t_each_level_has_its_word},
            {"another_list_of_targets_is_not_proven", t_another_list_of_targets_is_not_proven},
            {"the_answer_to_another_question_is_not_proven", t_the_answer_to_another_question_is_not_proven},
            {"the_machines_come_back", t_the_machines_come_back},
            {"one_check_comes_back_and_lands_nothing", t_one_check_comes_back_and_lands_nothing})
