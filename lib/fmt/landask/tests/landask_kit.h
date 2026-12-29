#ifndef LIB_FMT_LANDASK_TESTS_LANDASK_KIT_H
#define LIB_FMT_LANDASK_TESTS_LANDASK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/landproof/landproof.h"
#include "lib/fmt/landask/landask.h"

enum {
    LANDASK_KIT_RULES = 1,
    LANDASK_KIT_IMAGE = 2,
    LANDASK_KIT_PROGRAM = 3,
    LANDASK_KIT_JUDGE = 4,
    LANDASK_KIT_GONE = 5,
    LANDASK_KIT_TREE_BYTE = 6,
    LANDASK_KIT_AHEAD_BYTE = 7,
    LANDASK_KIT_IMAGE_SECOND = 8,
    LANDASK_KIT_PROGRAM_SECOND = 9,
    LANDASK_KIT_THIRD_BYTE = 10,
    LANDASK_KIT_LOG = 12,
    LANDASK_KIT_NUMBER = 70,
    LANDASK_KIT_ASKER = 77,
    LANDASK_KIT_TARGET_COUNT = 3,
    LANDASK_KIT_CHECKS = 6,
    LANDASK_KIT_MACHINE = 5,
    LANDASK_KIT_WALL_MS = 600000,
    LANDASK_KIT_TEXT_BYTES = 2048,
    LANDASK_KIT_TREE_ROWS = 3,
    LANDASK_KIT_TOOL_ROWS = 2,
};

#define LANDASK_KIT_MEMORY_BYTES UINT64_C(8000000000)
#define LANDASK_KIT_TREE "git:0123456789abcdef0123456789abcdef01234567"
#define LANDASK_KIT_AHEAD "git:89abcdef0123456789abcdef0123456789abcdef"
#define LANDASK_KIT_THIRD "git:3333333333333333333333333333333333333333"
#define LANDASK_KIT_TARGETS "//lib/a:a_test //lib/b:b_test //lib/c:c_test"
#define LANDASK_KIT_ONE "//lib/b:b_test"
#define LANDASK_KIT_OTHER "//lib/a:a_test"
#define LANDASK_KIT_PROJECT "simple"

typedef struct landask_kit {
    landquestion question;
    landask_case given;
    landask_found found;
    landask_tree trees[LANDASK_KIT_TREE_ROWS];
    landask_tools tools[LANDASK_KIT_TOOL_ROWS];
    landask_table table;
    buildask_question asked;
    buildask_question read_back;
    buildask_order order;
    buildask_answer service;
    buildask_answer translated;
    buildask_answer room;
    buildask_engine engines[1];
    buildask_rules rules;
    landproof proof;
    landproof_ask proof_ask;
    landproof_view view;
    char question_text[LANDASK_KIT_TEXT_BYTES];
    char build_text[LANDASK_KIT_TEXT_BYTES];
    char order_text[LANDASK_KIT_TEXT_BYTES];
    bool ready;
} landask_kit;

void landask_kit_begin(landask_kit *kit);
void landask_kit_rewrite(landask_kit *kit);
void landask_kit_sync_found(landask_kit *kit);
void landask_kit_use_one(landask_kit *kit);
void landask_kit_make_order(landask_kit *kit);
void landask_kit_make_answer(landask_kit *kit);
void landask_kit_make_red(landask_kit *kit);
__attribute__((warn_unused_result)) landproof_result landask_kit_judge(landask_kit *kit);
__attribute__((warn_unused_result)) bool landask_kit_is_hex(const uint8_t bytes[BUILDASK_DIGEST_BYTES], const char *expected);

#endif
