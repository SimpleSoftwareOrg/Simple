#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/boxorder/boxorder.h"

enum { FUZZ_FRAMES = 4 };

typedef struct fuzz_frame {
    const char *before;
    const char *after;
} fuzz_frame;

static const fuzz_frame fuzz_frames[FUZZ_FRAMES] = {
    {"", ""},
    {"boxorder 1\n", "end\n"},
    {"boxorder 1\ncwd /w\n", "arg /p\nend\n"},
    {"boxorder 1\ncwd /w\nenv A=\narg /p\n", "\nend\n"},
};

static boxorder fuzz_order;
static char fuzz_text[BOXORDER_BYTES + 1];
static char fuzz_store[BOXORDER_BYTES];
static char fuzz_again[BOXORDER_TEXT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t fuzz_fill(size_t used, const void *bytes, size_t len) {
    size_t room = sizeof fuzz_text - used;
    size_t count = len < room ? len : room;
    if (count > 0u) {
        memcpy(fuzz_text + used, bytes, count);
    }
    return used + count;
}

static void fuzz_read(size_t len) {
    static const boxorder zeros;
    if (!boxorder_read(&fuzz_order, fuzz_store, (core_str_t){fuzz_text, len})) {
        fuzz_require(memcmp(&fuzz_order, &zeros, sizeof zeros) == 0);
        return;
    }
    fuzz_require(boxorder_write(fuzz_again, &fuzz_order) == len);
    fuzz_require(memcmp(fuzz_again, fuzz_text, len) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    for (size_t place = 0; place < FUZZ_FRAMES; place++) {
        size_t used = fuzz_fill(0, fuzz_frames[place].before, strlen(fuzz_frames[place].before));
        used = fuzz_fill(used, data, size);
        used = fuzz_fill(used, fuzz_frames[place].after, strlen(fuzz_frames[place].after));
        fuzz_read(used);
    }
    return 0;
}
