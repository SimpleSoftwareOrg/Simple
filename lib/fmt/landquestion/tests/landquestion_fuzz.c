#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/landquestion/tests/landquestionkit.h"

static landquestionkit_text fuzz_back;
static landquestionkit_text fuzz_sample;
static landquestionkit_text fuzz_lines;
static landquestion fuzz_question;
static char fuzz_bytes[LANDQUESTION_TEXT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool fuzz_read(core_str_t input) {
    static const landquestion zeros;
    landquestion_digest digest;
    core_str_t back;
    memset(&fuzz_question, 1, sizeof fuzz_question);
    if (landquestion_read(input, &fuzz_question) != LANDQUESTION_FINE) {
        fuzz_require(memcmp(&fuzz_question, &zeros, sizeof zeros) == 0);
        return false;
    }
    digest = fuzz_question.digest;
    back = landquestionkit_write(&fuzz_back, &fuzz_question);
    fuzz_require(back.len > 0u && back.len < LANDQUESTION_TEXT_BYTES && core_str_eq(back, input));
    fuzz_require(landquestionkit_same(&digest, &fuzz_question.digest));
    return true;
}

static void fuzz_changed_bytes(core_str_t input, core_str_t sample) {
    fuzz_require(sample.len > 0u && sample.len < sizeof fuzz_bytes);
    memcpy(fuzz_bytes, sample.ptr, sample.len);
    fuzz_require(fuzz_read((core_str_t){fuzz_bytes, sample.len}));
    for (size_t place = 0; place + 2u < input.len; place += 3u) {
        size_t spot = ((size_t)(uint8_t)input.ptr[place] * 256u + (uint8_t)input.ptr[place + 1u]) % sample.len;
        fuzz_bytes[spot] = input.ptr[place + 2u];
        (void)fuzz_read((core_str_t){fuzz_bytes, sample.len});
    }
}

static void fuzz_picked_lines(core_str_t input, core_str_t sample) {
    bool in_order = input.len == LANDQUESTIONKIT_LINES;
    fuzz_require(core_buf_init(&fuzz_lines.into, fuzz_lines.bytes, sizeof fuzz_lines.bytes));
    for (size_t place = 0; place < input.len && place <= LANDQUESTIONKIT_LINES; place++) {
        size_t line = (uint8_t)input.ptr[place] % LANDQUESTIONKIT_LINES;
        in_order = in_order && line == place;
        core_buf_put_str(&fuzz_lines.into, landquestionkit_line(sample, line));
        core_buf_put_char(&fuzz_lines.into, '\n');
    }
    fuzz_require(fuzz_read(core_buf_str(&fuzz_lines.into)) == in_order);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    core_str_t sample;
    (void)fuzz_read(input);
    landquestionkit_question(&fuzz_question);
    sample = landquestionkit_write(&fuzz_sample, &fuzz_question);
    fuzz_changed_bytes(input, sample);
    fuzz_picked_lines(input, sample);
    return 0;
}
