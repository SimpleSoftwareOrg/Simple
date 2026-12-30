#ifndef LIB_DS_FRESHRULE_TESTS_FRESHRULE_KIT_H
#define LIB_DS_FRESHRULE_TESTS_FRESHRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/freshrule/freshrule.h"

enum { FRESHRULE_KIT_ROWS = 300, FRESHRULE_KIT_ENGINE = 5, FRESHRULE_KIT_IMAGE = 7, FRESHRULE_KIT_OLDEST = 40 };

typedef struct freshrule_kit {
    freshrule_night night;
    freshrule_target fresh[FRESHRULE_KIT_ROWS];
    freshrule_target stored[FRESHRULE_KIT_ROWS];
    freshrule_target runs[FRESHRULE_RUNS][FRESHRULE_KIT_ROWS];
} freshrule_kit;

__attribute__((warn_unused_result)) buildask_digest freshrule_kit_digest(uint8_t seed);
__attribute__((warn_unused_result)) freshrule_past freshrule_kit_past(uint64_t trusted, uint32_t nights_not_done);
__attribute__((warn_unused_result)) freshrule_proof freshrule_kit_proof(uint64_t answer, uint8_t engine, uint8_t image);
void freshrule_kit_night(freshrule_kit *kit, const char *fresh, const char *stored);
void freshrule_kit_run(freshrule_kit *kit, const char *word);
__attribute__((warn_unused_result)) bool freshrule_kit_same_past(const freshrule_past *left, const freshrule_past *right);
__attribute__((warn_unused_result)) bool freshrule_kit_same_doubt(const freshrule_doubt *left, const freshrule_doubt *right);
__attribute__((warn_unused_result)) bool freshrule_kit_no_doubt(const freshrule_result *result);

#endif
