#ifndef LIB_DS_JUDGECHANGE_TESTS_JUDGECHANGE_KIT_H
#define LIB_DS_JUDGECHANGE_TESTS_JUDGECHANGE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/judgechange/judgechange.h"

enum { JUDGECHANGE_KIT_PARTS = 4 };

typedef struct judgechange_kit {
    judgechange_verdict verdicts[JUDGECHANGE_VERDICTS + 1];
    judgechange_question question;
} judgechange_kit;

__attribute__((warn_unused_result)) judgechange_digest judgechange_kit_digest(uint8_t number);
__attribute__((warn_unused_result)) judgechange_judge judgechange_kit_judge(uint8_t gate, uint8_t toolchain, uint8_t policy, uint8_t image);
__attribute__((warn_unused_result)) judgechange_digest *judgechange_kit_part(judgechange_judge *judge, uint32_t part);
void judgechange_kit_begin(judgechange_kit *kit);
__attribute__((warn_unused_result)) bool judgechange_kit_begin_both(judgechange_kit *kit);
__attribute__((warn_unused_result)) judgechange_verdict *judgechange_kit_old(judgechange_kit *kit);
__attribute__((warn_unused_result)) judgechange_verdict *judgechange_kit_new(judgechange_kit *kit);

#endif
