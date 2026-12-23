#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/out/factory_out.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static fout_summary_t fz_whole;
static fout_summary_t fz_parts;
static char fz_whole_out[FOUT_SUMMARY_MAX];
static char fz_parts_out[FOUT_SUMMARY_MAX];

static void fz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t fz_step(const uint8_t *data, size_t size, size_t pos) {
    if (size == 0u) {
        return 1u;
    }
    size_t step = (size_t)data[pos % size] % 37u + 1u;
    return pos + step > size ? size - pos : step;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fout_count_reset(&fz_whole);
    fout_count_feed(&fz_whole, data, size);
    fout_count_finish(&fz_whole);
    size_t whole_len = fout_count_format(&fz_whole, fz_whole_out, sizeof fz_whole_out);
    fz_require(whole_len > 0u && whole_len < sizeof fz_whole_out);
    fz_require(fz_whole.pair_count <= FOUT_MAX_PAIRS);

    fout_count_reset(&fz_parts);
    size_t pos = 0;
    while (pos < size) {
        size_t part = fz_step(data, size, pos);
        fout_count_feed(&fz_parts, data + pos, part);
        pos += part;
    }
    fout_count_finish(&fz_parts);
    size_t parts_len = fout_count_format(&fz_parts, fz_parts_out, sizeof fz_parts_out);
    fz_require(parts_len == whole_len);
    fz_require(memcmp(fz_whole_out, fz_parts_out, whole_len) == 0);
    return 0;
}
