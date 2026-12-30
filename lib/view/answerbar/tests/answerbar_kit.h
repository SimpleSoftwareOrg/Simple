#ifndef LIB_VIEW_ANSWERBAR_TESTS_ANSWERBAR_KIT_H
#define LIB_VIEW_ANSWERBAR_TESTS_ANSWERBAR_KIT_H

#include "lib/view/answerbar/answerbar.h"

enum { ANSWERBAR_KIT_ASH = 7, ANSWERBAR_KIT_ROBIN = 8, ANSWERBAR_KIT_START = 1000000 };

typedef enum {
    ANSWERBAR_KIT_REVIEW = 0,
    ANSWERBAR_KIT_QUESTION,
    ANSWERBAR_KIT_DRAWINGS,
    ANSWERBAR_KIT_RELEASE,
    ANSWERBAR_KIT_NEWS,
    ANSWERBAR_KIT_KINDS
} answerbar_kit_kind;

typedef struct answerbar_kit {
    screenasks_book book;
    answerbar_bar bar;
    answerbar_decision decision;
    answerbar_given given;
    uint8_t newest[SCREENASKS_HASH_BYTES];
    uint32_t seed;
} answerbar_kit;

__attribute__((warn_unused_result)) answerbar_decision answerbar_kit_decision(answerbar_kit_kind kind);
__attribute__((warn_unused_result)) screenasks_number answerbar_kit_number(uint32_t seed);
__attribute__((warn_unused_result)) answerbar_moment answerbar_kit_moment(answerbar_kit *kit, uint64_t after);
void answerbar_kit_version(answerbar_kit *kit, uint32_t version);
__attribute__((warn_unused_result)) bool answerbar_kit_start(answerbar_kit *kit, answerbar_kit_kind kind);
__attribute__((warn_unused_result)) bool answerbar_kit_show(answerbar_kit *kit, uint64_t after);
__attribute__((warn_unused_result)) answerbar_told answerbar_kit_choose(answerbar_kit *kit, uint32_t slot, uint64_t after);
__attribute__((warn_unused_result)) answerbar_told answerbar_kit_give(answerbar_kit *kit, uint32_t slot, uint64_t after);
__attribute__((warn_unused_result)) answerbar_told answerbar_kit_touch(answerbar_kit *kit, uint64_t touched, uint64_t after);
__attribute__((warn_unused_result)) answerbar_told answerbar_kit_stored(answerbar_kit *kit, bool stored, uint64_t after);
__attribute__((warn_unused_result)) bool answerbar_kit_nothing_given(const answerbar_kit *kit);

#endif
