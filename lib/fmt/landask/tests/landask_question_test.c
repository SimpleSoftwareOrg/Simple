#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/landask/tests/landask_kit.h"

#define QUESTION_DIGEST_HEX "578ec105e40a5df17638b312a812d097595377f7db7e3f65d98cfb01fb0dc994"
#define LIST_DIGEST_HEX "768592c5243548da4dd5aad5b3840e75555dfffe94f8fddc9dd33783ee3f9e25"
#define ONE_DIGEST_HEX "7dad295aebaa76806515a80f71c5375a7c0a8c8f1d885e27717bc069280402b5"
#define LATEST_KEY_HEX "3cd56558cf50eb68d99c8ea6fa99afd4c35933b8f03e14723e03d576832f8d18"
#define GOOD_KEY_HEX "ae4a5be694b52adc5f447a954c5a360c248ed9416b69ae77b8277cad48c1621f"
#define ONE_KEY_HEX "ab40670d3683541176bf03f9f3743bb79d79a082ac7bce65ddef7143623cca30"
#define FRESH_KEY_HEX "91b01888a040873aced0f39bd83416b9079d1672550b993f9507a45b9d49be2a"

enum { EXTRA_TOOL_ROWS = 4, SMALL_CAP = 636, FIT_CAP = 637 };

static landask_kit g_kit;
static buildask_question g_zero;
static landask_tools g_more_tools[EXTRA_TOOL_ROWS];
static buildask_digest g_base_key;
static landquestion_digest g_base_digest;

static void check_case(ctest_t *test, const char *key_hex, size_t expected_len, const char *real_list) {
    core_buf_t into;
    buildask_rules check_rules = g_kit.rules;
    CHECK(test, g_kit.ready);
    CHECK(test, core_buf_init(&into, g_kit.build_text, sizeof g_kit.build_text));
    CHECK_EQ_U64(test, landask_question(&into, &g_kit.given, &g_kit.table, &g_kit.asked), LANDASK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&into), expected_len);
    CHECK(test, landask_kit_is_hex(g_kit.asked.key.bytes, key_hex));
    CHECK(test, buildask_question_read(core_buf_str(&into), &g_kit.read_back));
    CHECK(test, landask_kit_is_hex(g_kit.read_back.key.bytes, key_hex));
    CHECK_EQ_U64(test, memcmp(g_kit.read_back.asker.bytes, g_kit.question.digest.bytes, BUILDASK_DIGEST_BYTES), 0);
    check_rules.required = core_str_from_cstr(real_list);
    CHECK_EQ_U64(test, buildask_check(&g_kit.read_back, &check_rules), BUILDASK_NO_REASON);
}

static void t_each_use_has_its_build_question(ctest_t *test) {
    landask_kit_begin(&g_kit);
    CHECK(test, landask_kit_is_hex(g_kit.question.digest.bytes, QUESTION_DIGEST_HEX));
    CHECK(test, landask_kit_is_hex(g_kit.question.targets.bytes, LIST_DIGEST_HEX));
    check_case(test, LATEST_KEY_HEX, 636, LANDASK_KIT_TARGETS);
    g_kit.question.use = LANDQUESTION_GOOD;
    landask_kit_rewrite(&g_kit);
    check_case(test, GOOD_KEY_HEX, 634, LANDASK_KIT_TARGETS);
    landask_kit_begin(&g_kit);
    landask_kit_use_one(&g_kit);
    CHECK(test, landask_kit_is_hex(g_kit.question.targets.bytes, ONE_DIGEST_HEX));
    check_case(test, ONE_KEY_HEX, 649, LANDASK_KIT_ONE);
    landask_kit_begin(&g_kit);
    g_kit.given.store = BUILDASK_STORE_NONE;
    check_case(test, FRESH_KEY_HEX, 637, LANDASK_KIT_TARGETS);
}

static void prepare_more_tools(void) {
    landask_kit_begin(&g_kit);
    g_more_tools[0] = (landask_tools){{{LANDASK_KIT_IMAGE}}, {{LANDASK_KIT_PROGRAM}}};
    g_more_tools[1] = (landask_tools){{{LANDASK_KIT_IMAGE_SECOND}}, {{LANDASK_KIT_PROGRAM_SECOND}}};
    g_more_tools[2] = (landask_tools){{{LANDASK_KIT_IMAGE_SECOND}}, {{LANDASK_KIT_PROGRAM}}};
    g_more_tools[3] = (landask_tools){{{LANDASK_KIT_IMAGE}}, {{LANDASK_KIT_PROGRAM_SECOND}}};
    g_kit.table.tools = g_more_tools;
    g_kit.table.tool_count = EXTRA_TOOL_ROWS;
}

static void check_field(ctest_t *test, bool want_key, landask_field want_field) {
    core_buf_t into;
    bool key_changed;
    landask_kit_rewrite(&g_kit);
    CHECK(test, g_kit.ready);
    CHECK(test, core_buf_init(&into, g_kit.build_text, sizeof g_kit.build_text));
    CHECK_EQ_U64(test, landask_question(&into, &g_kit.given, &g_kit.table, &g_kit.asked), LANDASK_FINE);
    CHECK_EQ_U64(test, memcmp(g_kit.asked.asker.bytes, g_kit.question.digest.bytes, BUILDASK_DIGEST_BYTES), 0);
    CHECK(test, memcmp(g_kit.asked.asker.bytes, g_base_digest.bytes, BUILDASK_DIGEST_BYTES) != 0);
    key_changed = memcmp(g_kit.asked.key.bytes, g_base_key.bytes, BUILDASK_DIGEST_BYTES) != 0;
    CHECK_EQ_U64(test, key_changed, want_key);
    landask_kit_make_answer(&g_kit);
    CHECK_EQ_U64(test, landask_answer(&g_kit.given, &(const landask_reply){&g_kit.asked, &g_kit.service, &g_kit.found}, &g_kit.translated),
                 want_field);
}

static void check_key_fields(ctest_t *test) {
    prepare_more_tools();
    g_kit.question.tree = core_str_from_cstr(LANDASK_KIT_THIRD);
    check_field(test, true, LANDASK_HOLDS);
    prepare_more_tools();
    g_kit.question.tree_ahead = core_str_from_cstr(LANDASK_KIT_THIRD);
    check_field(test, true, LANDASK_HOLDS);
    prepare_more_tools();
    g_kit.question.targets.bytes[0] ^= 1u;
    check_field(test, true, LANDASK_TARGETS);
    prepare_more_tools();
    g_kit.question.rules_ahead.bytes[0] ^= 2u;
    check_field(test, true, LANDASK_RULES);
    prepare_more_tools();
    g_kit.question.image_ahead = (landquestion_digest){{LANDASK_KIT_IMAGE_SECOND}};
    check_field(test, true, LANDASK_HOLDS);
    prepare_more_tools();
    g_kit.question.program_ahead = (landquestion_digest){{LANDASK_KIT_PROGRAM_SECOND}};
    check_field(test, true, LANDASK_HOLDS);
    prepare_more_tools();
    g_kit.question.use = LANDQUESTION_GOOD;
    check_field(test, true, LANDASK_HOLDS);
}

static void t_every_field_of_the_landing_question_arrives(ctest_t *test) {
    landask_kit_begin(&g_kit);
    g_base_key = g_kit.asked.key;
    g_base_digest = g_kit.question.digest;
    check_key_fields(test);
    prepare_more_tools();
    g_kit.question.target_count = 4;
    check_field(test, false, LANDASK_TARGET_COUNT);
    prepare_more_tools();
    g_kit.question.required_checks_ahead = 7;
    check_field(test, false, LANDASK_CHECKS);
    prepare_more_tools();
    g_kit.question.gone_count = 2;
    check_field(test, false, LANDASK_GONE_COUNT);
    prepare_more_tools();
    g_kit.question.gone.bytes[0] ^= 1u;
    check_field(test, false, LANDASK_GONE);
    prepare_more_tools();
    g_kit.question.judge.bytes[0] ^= 1u;
    check_field(test, false, LANDASK_JUDGE);
}

static void check_refusal(ctest_t *test, landask_refusal expected) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, g_kit.build_text, sizeof g_kit.build_text));
    core_buf_put_str(&into, core_str_from_cstr("keep"));
    CHECK_EQ_U64(test, landask_question(&into, &g_kit.given, &g_kit.table, &g_kit.asked), expected);
    CHECK(test, core_str_eq(core_buf_str(&into), core_str_from_cstr("keep")));
    CHECK_EQ_U64(test, memcmp(&g_kit.asked, &g_zero, sizeof g_zero), 0);
}

static void t_foreign_tools_are_refused(ctest_t *test) {
    landask_kit_begin(&g_kit);
    g_kit.question.program_ahead = (landquestion_digest){{LANDASK_KIT_PROGRAM_SECOND}};
    check_refusal(test, LANDASK_UNKNOWN_TOOLS);
    landask_kit_begin(&g_kit);
    g_kit.question.image_ahead = (landquestion_digest){{77}};
    check_refusal(test, LANDASK_UNKNOWN_TOOLS);
    landask_kit_begin(&g_kit);
    g_kit.table.trees = &g_kit.trees[1];
    g_kit.table.tree_count = 1;
    check_refusal(test, LANDASK_UNKNOWN_TREE);
    landask_kit_begin(&g_kit);
    g_kit.trees[0].tree = (buildask_digest){{0}};
    check_refusal(test, LANDASK_UNKNOWN_TREE);
    landask_kit_begin(&g_kit);
    g_kit.table.tree_count = 1;
    check_refusal(test, LANDASK_UNKNOWN_TREE_AHEAD);
    landask_kit_begin(&g_kit);
    g_kit.trees[1].tree = (buildask_digest){{0}};
    check_refusal(test, LANDASK_UNKNOWN_TREE_AHEAD);
    CHECK(test, strcmp(landask_refusal_text(LANDASK_FINE), "") == 0);
    CHECK(test, strcmp(landask_refusal_text(LANDASK_UNKNOWN_TOOLS), "the image and the build program are not in the table") == 0);
    CHECK(test, strcmp(landask_refusal_text(LANDASK_REFUSALS), "") == 0);
}

static void t_another_name_is_not_the_one_target(ctest_t *test) {
    landask_kit_begin(&g_kit);
    landask_kit_use_one(&g_kit);
    g_kit.given.target = core_str_from_cstr(LANDASK_KIT_OTHER);
    check_refusal(test, LANDASK_OTHER_TARGET);
    g_kit.given.target = core_str_from_cstr("");
    check_refusal(test, LANDASK_OTHER_TARGET);
    landask_kit_begin(&g_kit);
    landask_kit_use_one(&g_kit);
    g_kit.question.target_count = 2;
    check_refusal(test, LANDASK_OTHER_TARGET);
}

static void t_nothing_required_is_refused(ctest_t *test) {
    core_buf_t into;
    landask_kit_begin(&g_kit);
    g_kit.question.target_count = 0;
    g_kit.question.targets = (landquestion_digest){{0}};
    check_refusal(test, LANDASK_NOTHING_REQUIRED);
    landask_kit_begin(&g_kit);
    g_kit.given.project = core_str_from_cstr("");
    check_refusal(test, LANDASK_NOT_WRITTEN);
    landask_kit_begin(&g_kit);
    CHECK(test, core_buf_init(&into, g_kit.build_text, SMALL_CAP));
    CHECK_EQ_U64(test, landask_question(&into, &g_kit.given, &g_kit.table, &g_kit.asked), LANDASK_NOT_WRITTEN);
    CHECK_EQ_U64(test, core_buf_len(&into), 0);
    CHECK_EQ_U64(test, memcmp(&g_kit.asked, &g_zero, sizeof g_zero), 0);
    CHECK(test, core_buf_init(&into, g_kit.build_text, FIT_CAP));
    CHECK_EQ_U64(test, landask_question(&into, &g_kit.given, &g_kit.table, &g_kit.asked), LANDASK_FINE);
    CHECK_EQ_U64(test, core_buf_len(&into), SMALL_CAP);
}

CTEST_SUITE("landask_question",
            {"each_use_has_its_build_question", t_each_use_has_its_build_question},
            {"every_field_of_the_landing_question_arrives", t_every_field_of_the_landing_question_arrives},
            {"foreign_tools_are_refused", t_foreign_tools_are_refused},
            {"another_name_is_not_the_one_target", t_another_name_is_not_the_one_target},
            {"nothing_required_is_refused", t_nothing_required_is_refused})
