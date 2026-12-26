#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/shline/tests/shline_dump.h"

enum { FUZZ_BYTES = SHLINE_BYTES + 64 };

typedef struct fuzz_frame {
    const char *before;
    const char *after;
} fuzz_frame;

static const fuzz_frame fuzz_frames[] = {
    {"", ""}, {"a <<E\n", "\nE\n"}, {"for x in ", "; do a; done"}, {"a {", ",b}c"}, {"if a; then ", "\nfi"}, {"a \"", "\""},
};

static const char *const fuzz_words[] = {
    "a", " ", "\n", ";", "&&", "||", "|", "!", "( ", ")", "if ", "then ", "else ", "fi", "for x in ", "do ", "done", ">", ">>", "<", "2>&1", "<<E ", "\nE\n",
    "'", "\"", "\\", "\\\n", "$", "$X", "${X}", "$?", "X=", "{", "}", ",", "[", "]", "*", "?", "#",
};

static shline fuzz_line;
static char fuzz_text[FUZZ_BYTES];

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
    if (shline_read(&fuzz_line, (core_str_t){fuzz_text, len}) == SHLINE_READ) {
        fuzz_require(shline_dump_whole(&fuzz_line));
        fuzz_require(fuzz_line.used <= len && fuzz_line.reason == SHLINE_FINE);
        return;
    }
    fuzz_require(fuzz_line.reason != SHLINE_FINE && fuzz_line.place <= len);
    fuzz_require(shline_dump_empty(&fuzz_line));
}

static void fuzz_read_words(const uint8_t *data, size_t size) {
    size_t used = 0;
    for (size_t place = 0; place < size; place++) {
        const char *word = fuzz_words[data[place] % (sizeof fuzz_words / sizeof fuzz_words[0])];
        used = fuzz_fill(used, word, strlen(word));
    }
    fuzz_read(used);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    for (size_t place = 0; place < sizeof fuzz_frames / sizeof fuzz_frames[0]; place++) {
        size_t used = fuzz_fill(0, fuzz_frames[place].before, strlen(fuzz_frames[place].before));
        used = fuzz_fill(used, data, size);
        used = fuzz_fill(used, fuzz_frames[place].after, strlen(fuzz_frames[place].after));
        fuzz_read(used);
    }
    fuzz_read_words(data, size);
    return 0;
}
