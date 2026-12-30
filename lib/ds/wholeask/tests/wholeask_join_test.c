#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/wholeask/tests/wholeask_kit.h"
#include "lib/ds/wholeask/wholeask.h"

enum { PAIRS = 18, PART_PAIRS = 6, BOTH = BUILDASK_RELEASE | BUILDASK_SANITIZER, WHOLE_KINDS = 3 };

static void expect(ctest_t *test, wholeask_kit *kit, buildask_verdict verdict, buildask_reason reason) {
    buildask_judged judged = wholeask_kit_join(kit);
    CHECK_EQ_I64(test, judged.verdict, verdict);
    CHECK_EQ_STR(test, buildask_reason_text(judged.reason), buildask_reason_text(reason));
    CHECK(test, kit->agreed);
}

static void expect_missing(ctest_t *test, const wholeask_kit *kit, const char *name, uint64_t pairs) {
    CHECK(test, core_str_eq(kit->joined.missing.name, core_str_from_cstr(name)));
    CHECK_EQ_U64(test, kit->joined.missing.pairs, pairs);
}

static void as_without(ctest_t *test, wholeask_kit *kit) {
    buildask_judged alone = buildask_judge(&kit->parts[0], &kit->question, &kit->rules);
    expect(test, kit, alone.verdict, alone.reason);
    CHECK(test, memcmp(&kit->into, &kit->parts[0], sizeof kit->into) == 0);
}

static wholeask_kit *one_part(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL && wholeask_kit_cut(kit, 1));
    return kit;
}

static void t_with_one_part_the_answer_is_the_same(ctest_t *test) {
    wholeask_kit *kit = one_part(test);
    as_without(test, kit);
    CHECK_EQ_I64(test, kit->joined.judged.verdict, BUILDASK_GREEN);
    wholeask_kit_red(&kit->parts[0], 1, "r1");
    as_without(test, kit);
    CHECK_EQ_I64(test, kit->joined.judged.verdict, BUILDASK_RED);
    wholeask_kit_answer(kit, 0);
    kit->parts[0].required = 5;
    as_without(test, kit);
    wholeask_kit_answer(kit, 0);
    kit->parts[0].verdict = BUILDASK_MACHINE_FAULT;
    as_without(test, kit);
    wholeask_kit_answer(kit, 0);
    kit->parts[0].check_count = 0;
    as_without(test, kit);
    wholeask_kit_answer(kit, 0);
    kit->parts[0].key.bytes[0] ^= 1u;
    as_without(test, kit);
}

static void t_one_part_without_an_answer_is_not_proven(ctest_t *test) {
    wholeask_kit *kit = one_part(test);
    kit->answers.parts[0] = NULL;
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    CHECK_EQ_U64(test, kit->into.required, PAIRS);
    kit->question.use = BUILDASK_LOOK;
    kit->cut.questions[0].use = BUILDASK_LOOK;
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
}

static void t_all_parts_green_is_green(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    for (uint32_t parts = 2; parts <= BUILDASK_PARTS; parts++) {
        CHECK(test, wholeask_kit_cut(kit, parts));
        expect(test, kit, BUILDASK_GREEN, BUILDASK_NO_REASON);
        expect_missing(test, kit, "", 0);
        CHECK_EQ_U64(test, kit->into.required, PAIRS);
        CHECK_EQ_U64(test, kit->into.covered, PAIRS);
        CHECK(test, memcmp(&kit->into.key, &kit->question.key, sizeof kit->question.key) == 0);
        CHECK(test, memcmp(&kit->into.asker, &kit->question.asker, sizeof kit->question.asker) == 0);
    }
}

static wholeask_kit *with_other_byte(size_t place, uint8_t change) {
    wholeask_kit *kit = wholeask_kit_three();
    if (kit == NULL) return NULL;
    ((uint8_t *)&kit->cut.questions[1])[place] ^= change;
    if (!wholeask_kit_key(&kit->cut.questions[1])) return NULL;
    wholeask_kit_answer(kit, 1);
    return kit;
}

static void t_two_parts_of_different_trees_are_not_an_answer(ctest_t *test) {
    wholeask_kit *kit = with_other_byte(offsetof(buildask_question, tree), 8);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
    expect_missing(test, kit, "//t:00001", PART_PAIRS);
    CHECK_EQ_U64(test, kit->into.covered, PAIRS - PART_PAIRS);
}

static void t_a_part_with_any_other_field_is_not_an_answer(ctest_t *test) {
    static const size_t places[] = {offsetof(buildask_question, against), offsetof(buildask_question, required), offsetof(buildask_question, engine),
                                    offsetof(buildask_question, image), offsetof(buildask_question, policy), offsetof(buildask_question, kind),
                                    offsetof(buildask_question, wall_limit_ms), offsetof(buildask_question, memory_limit_bytes)};
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        wholeask_kit *kit = with_other_byte(places[index], 1);
        CHECK(test, kit != NULL);
        if (kit != NULL) expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
    }
}

static void ask_again(ctest_t *test, wholeask_kit *kit) {
    CHECK(test, wholeask_kit_key(&kit->cut.questions[1]));
    wholeask_kit_answer(kit, 1);
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
}

static void t_a_part_with_another_use_store_or_project_is_not_an_answer(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->cut.questions[1].use = BUILDASK_LOOK;
    ask_again(test, kit);
    kit = wholeask_kit_three();
    kit->cut.questions[1].store = BUILDASK_STORE_NONE;
    ask_again(test, kit);
    kit = wholeask_kit_three();
    kit->cut.questions[1].project = core_str_from_cstr("other");
    ask_again(test, kit);
    kit = wholeask_kit_three();
    kit->question.modes = BOTH;
    CHECK(test, wholeask_kit_key(&kit->question));
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
}

static void t_the_places_of_the_parts_count(ctest_t *test) {
    static const uint32_t wrong[] = {2, 0, BUILDASK_PARTS + 1};
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    buildask_question second = kit->cut.questions[1];
    kit->cut.questions[1] = kit->cut.questions[2];
    kit->cut.questions[2] = second;
    kit->answers.parts[1] = &kit->parts[2];
    kit->answers.parts[2] = &kit->parts[1];
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        kit = wholeask_kit_three();
        kit->cut.parts = wrong[index];
        expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
    }
}

static void t_a_missing_part_is_not_proven(ctest_t *test) {
    static const char *const names[] = {"//t:00000", "//t:00001", "//t:00002"};
    wholeask_kit *kit = NULL;
    for (uint32_t part = 0; part < BUILDASK_PARTS; part++) {
        kit = wholeask_kit_three();
        CHECK(test, kit != NULL);
        if (kit == NULL) return;
        kit->answers.parts[part] = NULL;
        expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
        expect_missing(test, kit, names[part], PART_PAIRS);
    }
    memset(&kit->answers, 0, sizeof kit->answers);
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    expect_missing(test, kit, names[0], PAIRS);
    CHECK_EQ_U64(test, kit->into.level, 0);
    CHECK_EQ_U64(test, kit->into.required, PAIRS);
    CHECK_EQ_U64(test, kit->into.covered, 0);
}

static void t_parts_without_the_checks_are_not_proven(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->parts[0].check_count = 0;
    kit->parts[0].not_covered = core_str_from_cstr("the checks of the gate");
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
    kit->parts[1].check_count = 1;
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_CHECK_MISSING);
}

static void with_lists(ctest_t *test, const char *second, const char *third, buildask_reason reason) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL && wholeask_kit_ask(kit, 1, second, WHOLEASK_KIT_ALL_MODES));
    CHECK(test, wholeask_kit_ask(kit, 2, third, WHOLEASK_KIT_ALL_MODES));
    expect(test, kit, reason == BUILDASK_NO_REASON ? BUILDASK_GREEN : BUILDASK_NOT_PROVEN, reason);
}

static void t_a_target_in_no_part_is_not_proven(ctest_t *test) {
    const wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    with_lists(test, "14", "2", BUILDASK_NOT_COVERED);
    expect_missing(test, kit, "//t:00005", 3);
    CHECK_EQ_U64(test, kit->joined.missing.modes, WHOLEASK_KIT_ALL_MODES);
    with_lists(test, "14", "14", BUILDASK_NOT_COVERED);
    expect_missing(test, kit, "//t:00002", PART_PAIRS);
    CHECK_EQ_U64(test, kit->into.covered, PAIRS - PART_PAIRS);
    with_lists(test, "14", "256", BUILDASK_FEWER_TARGETS);
}

static void t_a_target_in_two_parts_counts_once(ctest_t *test) {
    const wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    with_lists(test, "145", "25", BUILDASK_NO_REASON);
    CHECK_EQ_U64(test, kit->into.covered, PAIRS);
    CHECK_EQ_U64(test, kit->into.ran, PAIRS + 3u);
    with_lists(test, "14", "1245", BUILDASK_NO_REASON);
    CHECK_EQ_U64(test, kit->into.covered, PAIRS);
}

static wholeask_kit *two_by_mode(ctest_t *test, uint32_t first, const char *digits, uint32_t second) {
    static const wholeask_time times[] = {{5, BUILDASK_RELEASE}, {5, BUILDASK_RELEASE}};
    wholeask_kit *kit = wholeask_kit_case(times, 2);
    CHECK(test, kit != NULL);
    if (kit == NULL) return NULL;
    kit->question.modes = BOTH;
    CHECK(test, wholeask_kit_key(&kit->question) && wholeask_kit_cut(kit, 2));
    CHECK(test, wholeask_kit_ask(kit, 0, "01", first) && wholeask_kit_ask(kit, 1, digits, second));
    return kit;
}

static void t_a_pair_told_twice_does_not_hide_a_missing_one(ctest_t *test) {
    wholeask_kit *kit = two_by_mode(test, BUILDASK_RELEASE, "0", BOTH);
    if (kit == NULL) return;
    CHECK_EQ_U64(test, kit->parts[0].covered + kit->parts[1].covered, 4);
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    expect_missing(test, kit, "//t:00001", 1);
    CHECK_EQ_U64(test, kit->joined.missing.modes, BUILDASK_SANITIZER);
    CHECK_EQ_U64(test, kit->into.required, 4);
    CHECK_EQ_U64(test, kit->into.covered, 3);
}

static void t_parts_that_were_cut_by_mode_are_joined(ctest_t *test) {
    wholeask_kit *kit = two_by_mode(test, BUILDASK_RELEASE, "01", BUILDASK_SANITIZER);
    if (kit == NULL) return;
    expect(test, kit, BUILDASK_GREEN, BUILDASK_NO_REASON);
    CHECK_EQ_U64(test, kit->into.covered, 4);
    kit = two_by_mode(test, BUILDASK_RELEASE, "01", BUILDASK_RELEASE);
    if (kit == NULL) return;
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    expect_missing(test, kit, "//t:00000", 2);
}

static void t_one_red_is_red_at_once(ctest_t *test) {
    for (uint32_t part = 0; part < BUILDASK_PARTS; part++) {
        wholeask_kit *kit = wholeask_kit_three();
        CHECK(test, kit != NULL);
        if (kit == NULL) return;
        memset(&kit->answers, 0, sizeof kit->answers);
        wholeask_kit_answer(kit, part);
        wholeask_kit_red(&kit->parts[part], 1, "r1");
        expect(test, kit, BUILDASK_RED, BUILDASK_NO_REASON);
        CHECK_EQ_U64(test, kit->into.red, 1);
    }
}

static void t_red_counts_more_than_all_that_is_missing(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->parts[0].verdict = BUILDASK_MACHINE_FAULT;
    kit->parts[1].covered = 0;
    wholeask_kit_red(&kit->parts[2], 1, "r1");
    expect(test, kit, BUILDASK_RED, BUILDASK_NO_REASON);
    kit = with_other_byte(offsetof(buildask_question, tree), 8);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    wholeask_kit_red(&kit->parts[1], 1, "r1");
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_OTHER_QUESTION);
    CHECK_EQ_U64(test, kit->into.red, 0);
}

static void t_a_machine_fault_is_neither_red_nor_green(ctest_t *test) {
    wholeask_kit *kit = wholeask_kit_three();
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    wholeask_kit_red(&kit->parts[1], 1, "r1");
    kit->parts[1].verdict = BUILDASK_MACHINE_FAULT;
    expect(test, kit, BUILDASK_MACHINE_FAULT, BUILDASK_NO_REASON);
    CHECK_EQ_U64(test, kit->into.red, 0);
    CHECK_EQ_U64(test, kit->into.covered, PAIRS - PART_PAIRS);
    kit->answers.parts[2] = NULL;
    expect(test, kit, BUILDASK_NOT_PROVEN, BUILDASK_NOT_COVERED);
    CHECK_EQ_U64(test, kit->into.red, 0);
}

static void change_all(wholeask_kit *kit, uint32_t which) {
    buildask_question *questions[] = {&kit->question, &kit->cut.questions[0], &kit->cut.questions[1], &kit->cut.questions[2]};
    for (uint32_t index = 0; index <= BUILDASK_PARTS; index++) {
        if (which == 0) questions[index]->use = BUILDASK_LOOK;
        if (which == 1) questions[index]->kind = BUILDASK_REQUIRED;
        if (which == 2) questions[index]->image.bytes[0] = 9;
        questions[index]->key = (buildask_digest){{(uint8_t)(index + 1u)}};
    }
    for (uint32_t part = 0; part < BUILDASK_PARTS; part++) wholeask_kit_answer(kit, part);
}

static void t_a_question_that_cannot_be_cut_is_never_joined(ctest_t *test) {
    static const buildask_reason reasons[WHOLE_KINDS] = {BUILDASK_OTHER_QUESTION, BUILDASK_OTHER_QUESTION, BUILDASK_OTHER_IMAGE};
    for (uint32_t which = 0; which < WHOLE_KINDS; which++) {
        wholeask_kit *kit = wholeask_kit_three();
        CHECK(test, kit != NULL);
        if (kit == NULL) return;
        change_all(kit, which);
        expect(test, kit, BUILDASK_NOT_PROVEN, reasons[which]);
        wholeask_kit_red(&kit->parts[1], 1, "r1");
        expect(test, kit, BUILDASK_NOT_PROVEN, reasons[which]);
        CHECK_EQ_U64(test, kit->into.red, 0);
        CHECK_EQ_U64(test, kit->into.required, PAIRS);
        kit->answers.parts[0] = NULL;
        expect(test, kit, BUILDASK_NOT_PROVEN, reasons[which]);
        expect_missing(test, kit, "", 0);
    }
}

CTEST_SUITE("wholeask_join", {"with_one_part_the_answer_is_the_same", t_with_one_part_the_answer_is_the_same},
            {"one_part_without_an_answer_is_not_proven", t_one_part_without_an_answer_is_not_proven},
            {"all_parts_green_is_green", t_all_parts_green_is_green},
            {"two_parts_of_different_trees_are_not_an_answer", t_two_parts_of_different_trees_are_not_an_answer},
            {"a_part_with_any_other_field_is_not_an_answer", t_a_part_with_any_other_field_is_not_an_answer},
            {"a_part_with_another_use_store_or_project_is_not_an_answer", t_a_part_with_another_use_store_or_project_is_not_an_answer},
            {"the_places_of_the_parts_count", t_the_places_of_the_parts_count}, {"a_missing_part_is_not_proven", t_a_missing_part_is_not_proven},
            {"parts_without_the_checks_are_not_proven", t_parts_without_the_checks_are_not_proven},
            {"a_target_in_no_part_is_not_proven", t_a_target_in_no_part_is_not_proven},
            {"a_target_in_two_parts_counts_once", t_a_target_in_two_parts_counts_once},
            {"a_pair_told_twice_does_not_hide_a_missing_one", t_a_pair_told_twice_does_not_hide_a_missing_one},
            {"parts_that_were_cut_by_mode_are_joined", t_parts_that_were_cut_by_mode_are_joined},
            {"one_red_is_red_at_once", t_one_red_is_red_at_once},
            {"red_counts_more_than_all_that_is_missing", t_red_counts_more_than_all_that_is_missing},
            {"a_machine_fault_is_neither_red_nor_green", t_a_machine_fault_is_neither_red_nor_green},
            {"a_question_that_cannot_be_cut_is_never_joined", t_a_question_that_cannot_be_cut_is_never_joined})
