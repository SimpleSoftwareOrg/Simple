#include "ctest/ctest.h"
#include "tools/landmove/tests/landmove_kit.h"

static landmove_kit kit;

static void ask_first(void) {
    landmove_kit_begin(&kit);
    landmove_kit_ask(&kit);
}

static void a_question_about_something_else_is_refused(ctest_t *test) {
    landmove_kit_begin(&kit);
    kit.question.tree = kit.question.tree_ahead;
    landmove_kit_ask(&kit);
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the question is about another tree than that of the new commit"));
    landmove_kit_begin(&kit);
    kit.question.tree_ahead = kit.question.tree;
    landmove_kit_ask(&kit);
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the question follows another tree than that of the old commit"));
    landmove_kit_begin(&kit);
    kit.question.use = LANDQUESTION_ONE;
    landmove_kit_ask(&kit);
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the question is not one for the line latest"));
}

static void a_build_order_about_something_else_is_refused(ctest_t *test) {
    static const char other[] = "no-proof: the build order or its answer is about another question";
    ask_first();
    kit.build.question.tree.bytes[0] ^= 1u;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, other));
    ask_first();
    kit.build.question.required.bytes[0] ^= 1u;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, other));
}

static void an_old_answer(ctest_t *test) {
    static const char other[] = "no-proof: the build order or its answer is about another question";
    ask_first();
    kit.built.key.bytes[0] ^= 1u;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, other));
    ask_first();
    kit.built.asker.bytes[0] ^= 1u;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, other));
}

static void a_red_moves_nothing_also_when_the_engine_says_green(ctest_t *test) {
    ask_first();
    kit.built.red = 1;
    kit.built.reds[0].name = core_str_from_cstr("a_test");
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the build is red"));
    ask_first();
    kit.built.checks[0].said = BUILDASK_CHECK_RED;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the build is red"));
}

static void too_few_targets(ctest_t *test) {
    ask_first();
    kit.built.required = kit.built.covered = kit.built.ran = LANDMOVE_KIT_PAIRS - 2;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the answer proves too little: not the targets the rules require"));
    ask_first();
    kit.built.covered = kit.built.ran = LANDMOVE_KIT_PAIRS - 1;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the answer proves too little: something required did not run"));
}

static void a_weak_answer_is_refused(ctest_t *test) {
    ask_first();
    kit.built.verdict = BUILDASK_MACHINE_FAULT;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the machine of the build failed"));
    ask_first();
    kit.built.level = BUILDASK_REHEARSAL;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the answer comes from a rehearsal"));
    ask_first();
    kit.built.engine_class = BUILDASK_QUICK;
    landmove_kit_seal(&kit);
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the answer proves too little: another class of engine than the rules say"));
}

static void a_text_that_cannot_be_read_is_refused(ctest_t *test) {
    landmove_kit_good(&kit);
    kit.order.content.move.question.len--;
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the question cannot be read"));
    landmove_kit_good(&kit);
    kit.order.content.move.order.len--;
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the build order cannot be read"));
    landmove_kit_good(&kit);
    kit.order.content.move.answer.len = 0;
    CHECK(test, landmove_kit_refuses(&kit, "no-proof: the answer cannot be read"));
}

CTEST_SUITE("landmove_proof", {"a_question_about_something_else_is_refused", a_question_about_something_else_is_refused},
            {"a_build_order_about_something_else_is_refused", a_build_order_about_something_else_is_refused}, {"an_old_answer", an_old_answer},
            {"a_red_moves_nothing_also_when_the_engine_says_green", a_red_moves_nothing_also_when_the_engine_says_green},
            {"too_few_targets", too_few_targets}, {"a_weak_answer_is_refused", a_weak_answer_is_refused},
            {"a_text_that_cannot_be_read_is_refused", a_text_that_cannot_be_read_is_refused})
