#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/graphask/tests/graphask_kit.h"

enum { FUZZ_WORDS = 4, FUZZ_WORD_BYTES = 128 };

static graphask_state fuzz_state;
static graphask_kit_tree fuzz_tree;
static char fuzz_words[FUZZ_WORDS][FUZZ_WORD_BYTES];
static const char *fuzz_argv[FUZZ_WORDS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static size_t split_words(const uint8_t *data, size_t size) {
    size_t count = 0u;
    size_t offset = 0u;
    while (offset < size && count < FUZZ_WORDS) {
        size_t length = 0u;
        while (offset < size && data[offset] != 0u && length + 1u < FUZZ_WORD_BYTES) {
            fuzz_words[count][length] = (char)data[offset];
            length++;
            offset++;
        }
        fuzz_words[count][length] = '\0';
        fuzz_argv[count] = fuzz_words[count];
        count++;
        if (offset < size && data[offset] == 0u) offset++;
    }
    return count;
}

static bool fuzz_write(void *context, const char *bytes, size_t length) {
    (void)context;
    (void)bytes;
    (void)length;
    return true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    graphask_writer out = {NULL, fuzz_write};
    size_t count;
    if (size == 0u) return 0;
    graphask_kit_base(&fuzz_tree);
    if (graphask_kit_build(&fuzz_state, &fuzz_tree) != GRAPHASK_OK) return 0;
    count = split_words(data, size);
    if (count > 0u) {
        (void)graphask_run_args(&fuzz_state, (int)count, fuzz_argv, &out);
    }
    return 0;
}
