#include "lib/fmt/landask/tests/landask_kit.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

_Static_assert(sizeof(landquestion) == 288, "a new field of the question needs a case in every_field_of_the_landing_question_arrives");

static const landquestion landask_kit_plain = {
    {LANDASK_KIT_TREE, sizeof LANDASK_KIT_TREE - 1u},
    {LANDASK_KIT_AHEAD, sizeof LANDASK_KIT_AHEAD - 1u},
    LANDASK_KIT_TARGET_COUNT,
    {{0}},
    LANDASK_KIT_CHECKS,
    1,
    {{LANDASK_KIT_GONE}},
    {{LANDASK_KIT_RULES}},
    {{LANDASK_KIT_IMAGE}},
    {{LANDASK_KIT_PROGRAM}},
    {{LANDASK_KIT_JUDGE}},
    {{0}},
    LANDQUESTION_LATEST,
};

bool landask_kit_is_hex(const uint8_t bytes[BUILDASK_DIGEST_BYTES], const char *expected) {
    static const char digits[] = "0123456789abcdef";
    char written[BUILDASK_DIGEST_BYTES * 2u + 1u];
    for (size_t index = 0; index < BUILDASK_DIGEST_BYTES; index++) {
        written[index * 2u] = digits[bytes[index] >> 4u];
        written[index * 2u + 1u] = digits[bytes[index] & 0x0fu];
    }
    written[BUILDASK_DIGEST_BYTES * 2u] = '\0';
    return strcmp(written, expected) == 0;
}

void landask_kit_sync_found(landask_kit *kit) {
    const landquestion *question = &kit->question;
    kit->found = (landask_found){
        .target_count = question->target_count,
        .required_checks = question->required_checks_ahead,
        .gone_count = question->gone_count,
    };
    memcpy(kit->found.targets.bytes, question->targets.bytes, sizeof kit->found.targets.bytes);
    memcpy(kit->found.gone.bytes, question->gone.bytes, sizeof kit->found.gone.bytes);
    memcpy(kit->found.rules.bytes, question->rules_ahead.bytes, sizeof kit->found.rules.bytes);
    memcpy(kit->found.judge.bytes, question->judge.bytes, sizeof kit->found.judge.bytes);
}

void landask_kit_rewrite(landask_kit *kit) {
    core_buf_t into;
    kit->ready = core_buf_init(&into, kit->question_text, sizeof kit->question_text)
              && landquestion_write(&into, &kit->question) == LANDQUESTION_FINE;
}

void landask_kit_make_order(landask_kit *kit) {
    core_buf_t into;
    memset(&kit->order, 0, sizeof kit->order);
    kit->order.question.project = kit->given.project;
    kit->order.question.wall_limit_ms = kit->given.wall_limit_ms;
    kit->order.question.memory_limit_bytes = kit->given.memory_limit_bytes;
    kit->order.question.store = kit->given.store;
    kit->ready = kit->ready && core_buf_init(&into, kit->order_text, sizeof kit->order_text)
              && landproof_order(&into, &kit->order, &kit->question);
    kit->given.key = kit->order.question.key;
}

void landask_kit_make_answer(landask_kit *kit) {
    uint64_t pairs = kit->question.use == LANDQUESTION_ONE ? 2u : LANDASK_KIT_CHECKS;
    buildask_answer *answer = &kit->service;
    memset(answer, 0, sizeof *answer);
    answer->key = kit->asked.key;
    answer->asker = (buildask_digest){{LANDASK_KIT_ASKER}};
    answer->engine = (buildask_digest){{LANDASK_KIT_PROGRAM}};
    answer->log = (buildask_digest){{LANDASK_KIT_LOG}};
    answer->verdict = BUILDASK_GREEN;
    answer->level = BUILDASK_SHARED_MACHINE;
    answer->engine_class = BUILDASK_JUDGE;
    answer->machine = LANDASK_KIT_MACHINE;
    answer->required = pairs;
    answer->covered = pairs;
    answer->ran = pairs;
    answer->touched = 1;
    answer->touched_names[0] = core_str_from_cstr("lib/a/a.c");
    answer->check_count = 1;
    answer->checks[0] = (buildask_check_row){core_str_from_cstr("structure"), {{0}}, 0, 0, BUILDASK_CHECK_GREEN, BUILDASK_ALWAYS};
}

void landask_kit_make_red(landask_kit *kit) {
    kit->service.verdict = BUILDASK_RED;
    kit->service.red = 1;
    kit->service.first_red_ms = 123;
    kit->service.reds[0] = (buildask_red){
        .name = core_str_from_cstr(LANDASK_KIT_ONE),
        .text = core_str_from_cstr("failed"),
        .machine = LANDASK_KIT_MACHINE,
    };
}

void landask_kit_use_one(landask_kit *kit) {
    kit->question.use = LANDQUESTION_ONE;
    kit->question.target_count = 1;
    kit->ready = sha256_of(LANDASK_KIT_ONE, sizeof LANDASK_KIT_ONE - 1u, kit->question.targets.bytes);
    landask_kit_rewrite(kit);
    landask_kit_sync_found(kit);
    landask_kit_make_order(kit);
}

static void fill_table(landask_kit *kit) {
    kit->trees[0] = (landask_tree){core_str_from_cstr(LANDASK_KIT_TREE), {{LANDASK_KIT_TREE_BYTE}}};
    kit->trees[1] = (landask_tree){core_str_from_cstr(LANDASK_KIT_AHEAD), {{LANDASK_KIT_AHEAD_BYTE}}};
    kit->trees[2] = (landask_tree){core_str_from_cstr(LANDASK_KIT_THIRD), {{LANDASK_KIT_THIRD_BYTE}}};
    kit->tools[0] = (landask_tools){{{LANDASK_KIT_IMAGE}}, {{LANDASK_KIT_PROGRAM}}};
    kit->tools[1] = (landask_tools){{{LANDASK_KIT_IMAGE_SECOND}}, {{LANDASK_KIT_PROGRAM_SECOND}}};
    kit->table = (landask_table){kit->trees, LANDASK_KIT_TREE_ROWS, kit->tools, LANDASK_KIT_TOOL_ROWS};
    kit->engines[0] = (buildask_engine){{{LANDASK_KIT_PROGRAM}}, BUILDASK_JUDGE};
    kit->rules = (buildask_rules){.image = {{LANDASK_KIT_IMAGE}}, .engines = kit->engines, .engine_count = 1};
}

static void fill_case(landask_kit *kit) {
    kit->given = (landask_case){
        .question = &kit->question,
        .project = core_str_from_cstr(LANDASK_KIT_PROJECT),
        .target = core_str_from_cstr(LANDASK_KIT_ONE),
        .wall_limit_ms = LANDASK_KIT_WALL_MS,
        .memory_limit_bytes = LANDASK_KIT_MEMORY_BYTES,
        .modes = LANDPROOF_MODES,
        .store = BUILDASK_STORE_ANY,
    };
}

void landask_kit_begin(landask_kit *kit) {
    core_buf_t into;
    memset(kit, 0, sizeof *kit);
    kit->question = landask_kit_plain;
    kit->ready = sha256_of(LANDASK_KIT_TARGETS, sizeof LANDASK_KIT_TARGETS - 1u, kit->question.targets.bytes);
    if (kit->ready) {
        landask_kit_rewrite(kit);
    }
    fill_table(kit);
    fill_case(kit);
    landask_kit_sync_found(kit);
    landask_kit_make_order(kit);
    kit->ready = kit->ready && core_buf_init(&into, kit->build_text, sizeof kit->build_text)
              && landask_question(&into, &kit->given, &kit->table, &kit->asked) == LANDASK_FINE;
    landask_kit_make_answer(kit);
}

landproof_result landask_kit_judge(landask_kit *kit) {
    memset(&kit->proof, 0, sizeof kit->proof);
    kit->proof_ask = (landproof_ask){
        .question = &kit->question,
        .order = &kit->order,
        .rules = &kit->rules,
        .answer = &kit->translated,
        .number = LANDASK_KIT_NUMBER,
        .level = BUILDASK_SHARED_MACHINE,
    };
    landproof_judge(&kit->proof, &kit->proof_ask, &kit->room, &kit->view);
    return kit->view.result;
}
