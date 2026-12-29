#ifndef LIB_DS_TEXTPOOL_TESTS_TEXTPOOL_MODEL_H
#define LIB_DS_TEXTPOOL_TESTS_TEXTPOOL_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textpool/textpool.h"

enum { MODEL_BYTES = 255, MODEL_ROWS = 12, MODEL_TEXTS = 24, MODEL_GUARD = 16 };

typedef enum model_action { MODEL_PUT, MODEL_USE, MODEL_DROP, MODEL_WRONG, MODEL_ACTIONS } model_action;

typedef struct model_content {
    uint8_t bytes[MODEL_BYTES];
    uint8_t digest[TEXTPOOL_DIGEST_BYTES];
    uint32_t length;
    uint32_t uses;
    uint64_t dropped;
    bool stored;
} model_content;

typedef struct model_state {
    textpool pool;
    uint8_t bytes[MODEL_BYTES + MODEL_GUARD];
    textpool_row rows[MODEL_ROWS + 1];
} model_state;

typedef struct model {
    model_state now;
    model_state before;
    model_content texts[MODEL_TEXTS];
    uint64_t clock;
    uint32_t end;
    uint32_t moves;
    uint32_t gone;
    uint32_t fulls;
} model;

void model_begin(model *plain, uint32_t byte_count, uint32_t row_count);
__attribute__((warn_unused_result)) bool model_step(model *plain, model_action action, uint32_t which);

#endif
