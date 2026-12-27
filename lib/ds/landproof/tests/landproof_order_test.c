#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landproof/tests/landproof_kit.h"

enum { FLIP = 0x80 };

static landproof_kit g_kit;
static buildask_order g_read;
static char g_bytes[LANDPROOF_KIT_BYTES];

static const size_t digests[] = {
    offsetof(buildask_question, tree),   offsetof(buildask_question, against), offsetof(buildask_question, required),
    offsetof(buildask_question, policy), offsetof(buildask_question, image),   offsetof(buildask_question, engine),
    offsetof(buildask_question, asker),
};

static void refused(ctest_t *test) {
    core_buf_t into;
    CHECK(test, core_buf_init(&into, g_bytes, sizeof g_bytes));
    CHECK(test, buildask_order_write(&into, &g_kit.order));
    CHECK_EQ_U64(test, landproof_same(&g_kit.order, &g_kit.question), false);
    landproof_kit_answer(&g_kit, LANDPROOF_KIT_NUMBER);
    g_kit.answer.asker = (buildask_digest){{0}};
    memcpy(g_kit.answer.asker.bytes, g_kit.question.digest.bytes, sizeof g_kit.answer.asker.bytes);
    CHECK_EQ_U64(test, landproof_kit_judge(&g_kit), LANDPROOF_OTHER_QUESTION);
    CHECK_EQ_U64(test, landproof_kit_lands(&g_kit), false);
    CHECK_EQ_U64(test, g_kit.proof.count, 0);
}

static void t_an_order_for_something_else_with_the_right_digest_is_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof digests / sizeof digests[0]; index++) {
        uint8_t *digest;
        landproof_kit_begin(&g_kit);
        CHECK(test, landproof_same(&g_kit.order, &g_kit.question));
        digest = (uint8_t *)&g_kit.order.question + digests[index];
        digest[BUILDASK_DIGEST_BYTES - 1] ^= FLIP;
        refused(test);
    }
}

static void t_a_thinner_order_is_refused(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.order.question.modes = BUILDASK_RELEASE;
    refused(test);
    landproof_kit_begin(&g_kit);
    g_kit.order.question.use = BUILDASK_LOOK;
    refused(test);
    landproof_kit_begin(&g_kit);
    g_kit.order.question.kind = BUILDASK_FOLDER;
    refused(test);
    landproof_kit_begin(&g_kit);
    g_kit.order.question.targets = core_str_from_cstr("//lib/a:a_test");
    refused(test);
    g_kit.order.question.parts = 2;
    refused(test);
    g_kit.order.question.targets.len = 0;
    CHECK_EQ_U64(test, landproof_same(&g_kit.order, &g_kit.question), false);
}

static void t_each_line_has_its_own_kind_of_build(ctest_t *test) {
    static const uint32_t kinds[] = {0, BUILDASK_PARENTS, BUILDASK_WHOLE, BUILDASK_PARENTS};
    for (uint32_t use = LANDQUESTION_LATEST; use <= LANDQUESTION_ONE; use++) {
        landproof_kit_begin(&g_kit);
        g_kit.question.use = use;
        landproof_kit_order(&g_kit);
        CHECK(test, g_kit.ready);
        CHECK_EQ_U64(test, g_kit.order.question.kind, kinds[use]);
        CHECK(test, landproof_same(&g_kit.order, &g_kit.question));
        g_kit.question.use = use == LANDQUESTION_GOOD ? LANDQUESTION_LATEST : LANDQUESTION_GOOD;
        CHECK_EQ_U64(test, landproof_same(&g_kit.order, &g_kit.question), false);
    }
}

static void t_the_order_names_the_tree_by_its_git_id(ctest_t *test) {
    static const uint8_t start[] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef};
    static const uint8_t ahead[] = {0x89, 0xab, 0xcd, 0xef, 0x01, 0x23, 0x45, 0x67};
    static const uint8_t none[12];
    landproof_kit_begin(&g_kit);
    const buildask_question *build = &g_kit.order.question;
    CHECK_EQ_U64(test, memcmp(build->tree.bytes, start, sizeof start), 0);
    CHECK_EQ_U64(test, build->tree.bytes[19], 0x67);
    CHECK_EQ_U64(test, memcmp(build->tree.bytes + 20, none, sizeof none), 0);
    CHECK_EQ_U64(test, memcmp(build->against.bytes, ahead, sizeof ahead), 0);
}

static void t_a_tree_of_another_form_has_no_order(ctest_t *test) {
    static const char *const names[] = {"hg:0123456789abcdef0123456789abcdef01234567", "git:0123456789abcdef0123456789abcdef0123456",
                                        "git:0123456789abcdef0123456789abcdef0123456g", "0123456789abcdef0123456789abcdef01234567"};
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        landproof_kit_begin(&g_kit);
        g_kit.question.tree = core_str_from_cstr(names[index]);
        CHECK_EQ_U64(test, landproof_same(&g_kit.order, &g_kit.question), false);
        landproof_kit_order(&g_kit);
        CHECK_EQ_U64(test, g_kit.ready, false);
    }
}

static void t_the_order_is_written_and_read_again(ctest_t *test) {
    core_buf_t into;
    landproof_kit_begin(&g_kit);
    CHECK(test, core_buf_init(&into, g_bytes, sizeof g_bytes));
    g_kit.order.workspace = 17;
    g_kit.order.edit = 204;
    CHECK(test, landproof_order(&into, &g_kit.order, &g_kit.question));
    CHECK(test, buildask_order_read(core_buf_str(&into), &g_read));
    CHECK(test, landproof_same(&g_read, &g_kit.question));
    CHECK_EQ_U64(test, g_read.workspace, 17);
    CHECK_EQ_U64(test, g_read.edit, 204);
    CHECK_EQ_U64(test, g_read.question.wall_limit_ms, 600000);
    CHECK_EQ_U64(test, memcmp(&g_read.question.key, &g_kit.order.question.key, sizeof g_read.question.key), 0);
}

static void t_another_time_limit_is_the_same_question(ctest_t *test) {
    landproof_kit_begin(&g_kit);
    g_kit.order.question.wall_limit_ms = 1;
    g_kit.order.question.store = BUILDASK_STORE_NONE;
    CHECK(test, landproof_same(&g_kit.order, &g_kit.question));
}

static void t_what_cannot_be_written_is_no_order(ctest_t *test) {
    core_buf_t into;
    landproof_kit_begin(&g_kit);
    CHECK(test, core_buf_init(&into, g_bytes, 100));
    CHECK_EQ_U64(test, landproof_order(&into, &g_kit.order, &g_kit.question), false);
    CHECK_EQ_U64(test, core_buf_len(&into), 0);
    CHECK(test, core_buf_init(&into, g_bytes, sizeof g_bytes));
    g_kit.question.use = LANDQUESTION_ONE + 1;
    CHECK_EQ_U64(test, landproof_order(&into, &g_kit.order, &g_kit.question), false);
    g_kit.question.use = LANDQUESTION_LATEST;
    memset(&g_kit.question.targets, 0, sizeof g_kit.question.targets);
    CHECK_EQ_U64(test, landproof_order(&into, &g_kit.order, &g_kit.question), false);
}

CTEST_SUITE("landproof_order",
            {"an_order_for_something_else_with_the_right_digest_is_refused", t_an_order_for_something_else_with_the_right_digest_is_refused},
            {"a_thinner_order_is_refused", t_a_thinner_order_is_refused},
            {"each_line_has_its_own_kind_of_build", t_each_line_has_its_own_kind_of_build},
            {"the_order_names_the_tree_by_its_git_id", t_the_order_names_the_tree_by_its_git_id},
            {"a_tree_of_another_form_has_no_order", t_a_tree_of_another_form_has_no_order},
            {"the_order_is_written_and_read_again", t_the_order_is_written_and_read_again},
            {"another_time_limit_is_the_same_question", t_another_time_limit_is_the_same_question},
            {"what_cannot_be_written_is_no_order", t_what_cannot_be_written_is_no_order})
