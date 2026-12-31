#include <stdlib.h>
#include <string.h>

#include "lib/view/pagelook/tests/pagelook_kit.h"

enum { FUZZ_EDIT_BYTES = 3 };

typedef struct fuzz_answer {
    const uint8_t *data;
    size_t size;
    pagelook_asks whole;
} fuzz_answer;

static const char *const fuzz_hidden[] = {"\"note\":", "\"open\":", "\"helpers\":", "\"phone\":"};

static void fuzz_require(bool good) {
    if (!good) abort();
}

static void fuzz_edit(const fuzz_answer *raw, pagelook_answer *answer) {
    fuzz_require(answer->bytes > 0);
    for (size_t place = 1; place + FUZZ_EDIT_BYTES <= raw->size; place += FUZZ_EDIT_BYTES) {
        uint32_t target = raw->data[place] | (uint32_t)raw->data[place + 1] << 8u;
        answer->place[target % answer->bytes] = raw->data[place + 2];
    }
}

static pagelook_state fuzz_read(void *context, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    const fuzz_answer *raw = context;
    fuzz_require(ask->number > 0 && source->rows > 0 && source->rows <= SCREENDOC_ROWS_MAX && raw->size <= answer->capacity);
    if (raw->size > 0 && raw->data[0] % 2 == 1) {
        fuzz_require(raw->whole.ops != NULL && raw->whole.ops->read != NULL &&
                     raw->whole.ops->read(raw->whole.context, ask, source, answer) == PAGELOOK_READ);
        fuzz_edit(raw, answer);
        return PAGELOOK_READ;
    }
    if (raw->size > 0) memcpy(answer->place, raw->data, raw->size);
    answer->bytes = (uint32_t)raw->size;
    return PAGELOOK_READ;
}

static const pagelook_asks_ops fuzz_asks_ops = {.read = fuzz_read};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    look_kit *kit = pagelook_look_kit_begin();
    fuzz_answer raw = {.data = data, .size = size < PAGELOOK_ANSWER_BYTES ? size : PAGELOOK_ANSWER_BYTES, .whole = kit->asks};
    kit->asks = (pagelook_asks){.context = &raw, .ops = &fuzz_asks_ops};
    fuzz_require(look_kit_run(kit, PAGELOOK_ARENA_BYTES) == PAGELOOK_DONE);
    fuzz_require(look_kit_says("Signed in as Ash") && look_kit_clean(PAGELOOK_ARENA_BYTES));
    for (size_t index = 0; index < sizeof fuzz_hidden / sizeof *fuzz_hidden; index++) fuzz_require(!look_kit_says(fuzz_hidden[index]));
    if (size < 1 + FUZZ_EDIT_BYTES) fuzz_require(!look_kit_leaks());
    return 0;
}
