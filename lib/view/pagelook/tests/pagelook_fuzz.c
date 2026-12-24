#include <stdlib.h>
#include <string.h>

#include "lib/view/pagelook/tests/pagelook_kit.h"

typedef struct fuzz_answer {
    const uint8_t *data;
    size_t size;
} fuzz_answer;

static void fuzz_require(bool good) {
    if (!good) abort();
}

static pagelook_state fuzz_read(void *context, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    const fuzz_answer *raw = context;
    fuzz_require(ask->number > 0 && source->rows > 0 && source->rows <= SCREENDOC_ROWS_MAX && raw->size <= answer->capacity);
    if (raw->size > 0) memcpy(answer->place, raw->data, raw->size);
    answer->bytes = (uint32_t)raw->size;
    return PAGELOOK_READ;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_answer raw = {.data = data, .size = size < PAGELOOK_ANSWER_BYTES ? size : PAGELOOK_ANSWER_BYTES};
    look_kit *kit = look_kit_begin();
    kit->asks = (pagelook_asks){.context = &raw, .read = fuzz_read};
    fuzz_require(look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    fuzz_require(look_kit_says("Signed in as Ash") && look_kit_clean(PAGELOOK_ARENA_BYTES));
    return 0;
}
