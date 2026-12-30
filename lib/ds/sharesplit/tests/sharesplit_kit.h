#ifndef LIB_DS_SHARESPLIT_TESTS_SHARESPLIT_KIT_H
#define LIB_DS_SHARESPLIT_TESTS_SHARESPLIT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sharesplit/sharesplit.h"

enum { SHARESPLIT_KIT_RUNS = 4, SHARESPLIT_KIT_POINT = 10000 };

typedef struct sharesplit_kit_case {
    uint32_t before_ppm;
    uint32_t after_ppm;
    uint32_t count;
    sharesplit_run runs[SHARESPLIT_KIT_RUNS];
} sharesplit_kit_case;

typedef struct sharesplit_kit_result {
    bool taken;
    sharesplit_answer answer;
    sharesplit_part parts[SHARESPLIT_KIT_RUNS];
} sharesplit_kit_result;

__attribute__((warn_unused_result)) sharesplit_run sharesplit_kit_run(uint64_t run, uint64_t list_price);
__attribute__((warn_unused_result)) sharesplit_run sharesplit_kit_unpriced(uint64_t run);
__attribute__((warn_unused_result)) sharesplit_book *sharesplit_kit_book(uint32_t rises, uint64_t list_price, uint32_t rise_ppm);
__attribute__((warn_unused_result)) const sharesplit_kit_result *sharesplit_kit_add(const sharesplit_kit_case *given);
__attribute__((warn_unused_result)) const sharesplit_kit_result *sharesplit_kit_first(const sharesplit_kit_case *given);
__attribute__((warn_unused_result)) const sharesplit_kit_result *sharesplit_kit_one(uint64_t list_price, uint32_t rise_ppm);

#endif
