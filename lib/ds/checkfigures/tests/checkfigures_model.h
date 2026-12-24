#ifndef LIB_DS_CHECKFIGURES_TESTS_CHECKFIGURES_MODEL_H
#define LIB_DS_CHECKFIGURES_TESTS_CHECKFIGURES_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkfigures/checkfigures.h"

enum {
    CHECKFIGURES_MODEL_RECORD = 8,
    CHECKFIGURES_MODEL_CHECKS = 128,
    CHECKFIGURES_MODEL_CORNERS = 4,
    CHECKFIGURES_MODEL_KEYS = CHECKFIGURES_MODEL_CHECKS * CHECKFIGURES_MODEL_CORNERS,
    CHECKFIGURES_MODEL_ANSWERS = CHECKFIGURES_NO_SUCH_ROW + 1
};

typedef struct checkfigures_model_sums {
    uint32_t totals;
    uint32_t answers[CHECKFIGURES_MODEL_ANSWERS];
} checkfigures_model_sums;

extern checkfigures_model_sums checkfigures_model_total;

void checkfigures_model_begin(uint32_t capacity);
bool checkfigures_model_step(const uint8_t *record);
bool checkfigures_model_same(void);

#endif
