#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landask/tests/landask_kit.h"

#define LIST_TREE_KEY_HEX "0ce4169abbebc49b4002515ee28db5a36526aec8436b8d6e38ffe2116cddd162"
#define LIST_AHEAD_KEY_HEX "cdc42334f4890e0196d92dc985b6b9f29475d3bc8fa13f8bde2519d2c04f0982"

enum { LOG_TREE = 21, LOG_AHEAD = 22, SMALL_SECOND = 100 };

static landask_kit g_kit;
static landask_lists g_lists;
static landask_lists g_zero_lists;
static landask_listed g_listed;
static landask_listed g_zero_listed;
static buildask_answer g_tree_answer;
static buildask_answer g_ahead_answer;
static char g_ahead_text[LANDASK_KIT_TEXT_BYTES];

static void prepare_lists(void) {
    landask_kit_begin(&g_kit);
    g_kit.question.target_count = 0;
    g_kit.question.targets = (landquestion_digest){{0}};
    g_kit.question.required_checks_ahead = 0;
    g_kit.question.gone_count = 0;
    g_kit.question.gone = (landquestion_digest){{0}};
    landask_kit_rewrite(&g_kit);
    memset(&g_tree_answer, 0, sizeof g_tree_answer);
    memset(&g_ahead_answer, 0, sizeof g_ahead_answer);
}

static void fill_list_answers(void) {
    g_tree_answer.key = g_lists.tree.key;
    g_tree_answer.verdict = BUILDASK_GREEN;
    g_tree_answer.log = (buildask_digest){{LOG_TREE}};
    g_ahead_answer.key = g_lists.ahead.key;
    g_ahead_answer.verdict = BUILDASK_GREEN;
    g_ahead_answer.log = (buildask_digest){{LOG_AHEAD}};
}

static void check_list_questions(ctest_t *test, core_buf_t *tree_buf, core_buf_t *ahead_buf) {
    CHECK(test, landask_kit_is_hex(g_lists.tree.key.bytes, LIST_TREE_KEY_HEX));
    CHECK(test, landask_kit_is_hex(g_lists.ahead.key.bytes, LIST_AHEAD_KEY_HEX));
    CHECK(test, buildask_question_read(core_buf_str(tree_buf), &g_kit.read_back));
    CHECK(test, landask_kit_is_hex(g_kit.read_back.key.bytes, LIST_TREE_KEY_HEX));
    CHECK_EQ_U64(test, g_kit.read_back.kind, BUILDASK_REQUIRED);
    CHECK_EQ_U64(test, g_kit.read_back.use, BUILDASK_LOOK);
    CHECK(test, buildask_question_read(core_buf_str(ahead_buf), &g_kit.read_back));
    CHECK(test, landask_kit_is_hex(g_kit.read_back.key.bytes, LIST_AHEAD_KEY_HEX));
}

static void check_list_answers(ctest_t *test) {
    fill_list_answers();
    CHECK(test, landask_take_lists(&g_lists, &g_tree_answer, &g_ahead_answer, &g_listed));
    CHECK_EQ_U64(test, g_listed.targets.bytes[0], LOG_TREE);
    CHECK_EQ_U64(test, g_listed.targets_ahead.bytes[0], LOG_AHEAD);
    CHECK_EQ_U64(test, landask_take_lists(&g_lists, &g_ahead_answer, &g_tree_answer, &g_listed), false);
    CHECK_EQ_U64(test, memcmp(&g_listed, &g_zero_listed, sizeof g_zero_listed), 0);
}

static void t_one_question_gives_the_lists_of_both_trees(ctest_t *test) {
    core_buf_t tree_buf;
    core_buf_t ahead_buf;
    landask_list_bufs bufs = {&tree_buf, &ahead_buf};
    prepare_lists();
    CHECK(test, g_kit.ready);
    CHECK(test, core_buf_init(&tree_buf, g_kit.build_text, sizeof g_kit.build_text));
    CHECK(test, core_buf_init(&ahead_buf, g_ahead_text, sizeof g_ahead_text));
    CHECK_EQ_U64(test, landask_ask_lists(&bufs, &g_kit.given, &g_kit.table, &g_lists), LANDASK_FINE);
    check_list_questions(test, &tree_buf, &ahead_buf);
    check_list_answers(test);
}

static void check_list_refusal(ctest_t *test, const landask_list_bufs *bufs, landask_refusal expected) {
    CHECK_EQ_U64(test, landask_ask_lists(bufs, &g_kit.given, &g_kit.table, &g_lists), expected);
    CHECK(test, core_str_eq(core_buf_str(bufs->tree), core_str_from_cstr("keep")));
    CHECK(test, core_str_eq(core_buf_str(bufs->ahead), core_str_from_cstr("keep")));
    CHECK_EQ_U64(test, memcmp(&g_lists, &g_zero_lists, sizeof g_zero_lists), 0);
}

static void check_bad_list_answers(ctest_t *test) {
    fill_list_answers();
    g_tree_answer.verdict = BUILDASK_RED;
    CHECK_EQ_U64(test, landask_take_lists(&g_lists, &g_tree_answer, &g_ahead_answer, &g_listed), false);
    CHECK_EQ_U64(test, memcmp(&g_listed, &g_zero_listed, sizeof g_zero_listed), 0);
    fill_list_answers();
    g_ahead_answer.verdict = BUILDASK_RED;
    CHECK_EQ_U64(test, landask_take_lists(&g_lists, &g_tree_answer, &g_ahead_answer, &g_listed), false);
    CHECK_EQ_U64(test, memcmp(&g_listed, &g_zero_listed, sizeof g_zero_listed), 0);
    fill_list_answers();
    g_tree_answer.log = (buildask_digest){{0}};
    CHECK_EQ_U64(test, landask_take_lists(&g_lists, &g_tree_answer, &g_ahead_answer, &g_listed), false);
    CHECK_EQ_U64(test, memcmp(&g_listed, &g_zero_listed, sizeof g_zero_listed), 0);
    fill_list_answers();
    g_ahead_answer.log = (buildask_digest){{0}};
    CHECK_EQ_U64(test, landask_take_lists(&g_lists, &g_tree_answer, &g_ahead_answer, &g_listed), false);
    CHECK_EQ_U64(test, memcmp(&g_listed, &g_zero_listed, sizeof g_zero_listed), 0);
}

static void keep_both(ctest_t *test, core_buf_t *tree_buf, core_buf_t *ahead_buf, size_t ahead_cap) {
    CHECK(test, core_buf_init(tree_buf, g_kit.build_text, sizeof g_kit.build_text));
    CHECK(test, core_buf_init(ahead_buf, g_ahead_text, ahead_cap));
    core_buf_put_str(tree_buf, core_str_from_cstr("keep"));
    core_buf_put_str(ahead_buf, core_str_from_cstr("keep"));
}

static void t_half_an_answer_is_no_list(ctest_t *test) {
    core_buf_t tree_buf;
    core_buf_t ahead_buf;
    landask_list_bufs bufs = {&tree_buf, &ahead_buf};
    prepare_lists();
    CHECK(test, core_buf_init(&tree_buf, g_kit.build_text, sizeof g_kit.build_text));
    CHECK(test, core_buf_init(&ahead_buf, g_ahead_text, sizeof g_ahead_text));
    CHECK_EQ_U64(test, landask_ask_lists(&bufs, &g_kit.given, &g_kit.table, &g_lists), LANDASK_FINE);
    check_bad_list_answers(test);
    landask_kit_begin(&g_kit);
    landask_kit_use_one(&g_kit);
    keep_both(test, &tree_buf, &ahead_buf, sizeof g_ahead_text);
    check_list_refusal(test, &bufs, LANDASK_NO_LISTS_FOR_ONE);
    prepare_lists();
    keep_both(test, &tree_buf, &ahead_buf, SMALL_SECOND);
    check_list_refusal(test, &bufs, LANDASK_NOT_WRITTEN);
    prepare_lists();
    g_kit.trees[0].tree = (buildask_digest){{0}};
    keep_both(test, &tree_buf, &ahead_buf, sizeof g_ahead_text);
    check_list_refusal(test, &bufs, LANDASK_UNKNOWN_TREE);
}

CTEST_SUITE("landask_list",
            {"one_question_gives_the_lists_of_both_trees", t_one_question_gives_the_lists_of_both_trees},
            {"half_an_answer_is_no_list", t_half_an_answer_is_no_list})
