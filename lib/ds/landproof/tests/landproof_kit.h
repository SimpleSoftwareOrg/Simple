#ifndef LIB_DS_LANDPROOF_TESTS_LANDPROOF_KIT_H
#define LIB_DS_LANDPROOF_TESTS_LANDPROOF_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landproof/landproof.h"

enum { LANDPROOF_KIT_NUMBER = 70, LANDPROOF_KIT_RUN = 90, LANDPROOF_KIT_PAIRS = 6, LANDPROOF_KIT_LINES = 24, LANDPROOF_KIT_BYTES = 2048 };

#define LANDPROOF_KIT_TARGETS "//lib/a:a_test //lib/b:b_test //lib/c:c_test"

typedef struct landproof_kit {
    landproof proof;
    landquestion question;
    buildask_order order;
    buildask_rules rules;
    buildask_answer answer;
    buildask_answer room;
    landproof_line lines[LANDPROOF_KIT_LINES];
    landproof_ask ask;
    landproof_view view;
    bool ready;
    char text[LANDPROOF_KIT_BYTES];
} landproof_kit;

__attribute__((warn_unused_result)) core_str_t landproof_kit_name(uint64_t red);
void landproof_kit_question(landproof_kit *kit, uint64_t variant);
void landproof_kit_order(landproof_kit *kit);
void landproof_kit_answer(landproof_kit *kit, uint64_t number);
void landproof_kit_begin(landproof_kit *kit);
void landproof_kit_red(landproof_kit *kit, uint64_t reds);
void landproof_kit_line(landproof_kit *kit, uint64_t red, landproof_why why);
__attribute__((warn_unused_result)) landproof_result landproof_kit_judge(landproof_kit *kit);
__attribute__((warn_unused_result)) bool landproof_kit_lands(const landproof_kit *kit);

#endif
