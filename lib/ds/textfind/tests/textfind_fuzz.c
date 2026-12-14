#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/textfind/textfind.h"
#include "systems/money/pos/items/src/items_part.h"

enum { INPUT_MAX = 65536, HEADER_BYTES = 4, OFFSETS_ROOM = 4097, POS_HAY_MAX = 56, CAP_SPREAD = 4100 };

typedef struct model_text {
    uint32_t points[INPUT_MAX];
    uint32_t starts[INPUT_MAX + 1];
    uint32_t count;
    bool valid;
} model_text;

typedef struct fuzz_case {
    core_str_t needle;
    core_str_t pool;
    uint32_t cap;
} fuzz_case;

static model_text g_pool_model;
static model_text g_needle_model;
static uint32_t g_offsets[OFFSETS_ROOM];
static uint32_t g_expected[OFFSETS_ROOM];
static char g_folded[INPUT_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t sequence_length(unsigned char lead) {
    if (lead < 0x80) return 1;
    if ((lead & 0xE0) == 0xC0) return 2;
    if ((lead & 0xF0) == 0xE0) return 3;
    if ((lead & 0xF8) == 0xF0) return 4;
    return 0;
}

static uint32_t sequence_floor(uint32_t length) {
    static const uint32_t floors[5] = {0, 0, 0x80, 0x800, 0x10000};
    return floors[length];
}

static bool point_read(core_str_t text, uint32_t position, uint32_t *point, uint32_t *length) {
    unsigned char lead = (unsigned char)text.ptr[position];
    uint32_t value;
    *length = sequence_length(lead);
    if (*length == 0 || *length > text.len - position) return false;
    value = *length == 1u ? lead : lead & (0x7Fu >> *length);
    for (uint32_t index = 1; index < *length; index++) {
        unsigned char next = (unsigned char)text.ptr[position + index];
        if ((next & 0xC0) != 0x80) return false;
        value = (value << 6) | (next & 0x3Fu);
    }
    *point = value;
    return value >= sequence_floor(*length) && value <= 0x10FFFF && (value < 0xD800 || value > 0xDFFF);
}

static void model_read(core_str_t text, model_text *model) {
    uint32_t position = 0;
    model->count = 0;
    model->valid = true;
    while (position < text.len && model->valid) {
        uint32_t length = 0;
        model->valid = point_read(text, position, &model->points[model->count], &length);
        model->starts[model->count] = position;
        model->count++;
        position += length;
    }
    model->starts[model->count] = (uint32_t)text.len;
}

static uint32_t point_folded(uint32_t point) {
    if (point >= 'A' && point <= 'Z') return point + 0x20;
    if (point >= 0x400 && point <= 0x40F) return point + 0x50;
    if (point >= 0x410 && point <= 0x42F) return point + 0x20;
    return point;
}

static bool model_match_at(uint32_t start) {
    if (g_needle_model.count > g_pool_model.count - start) return false;
    for (uint32_t index = 0; index < g_needle_model.count; index++) {
        if (point_folded(g_pool_model.points[start + index]) != point_folded(g_needle_model.points[index])) return false;
    }
    return true;
}

static uint32_t model_hits(const fuzz_case *input) {
    uint32_t hits = 0;
    if (input->cap == 0 || input->cap > 4096u || input->needle.len == 0 || input->needle.len > 256u) return 0;
    if (!g_pool_model.valid || !g_needle_model.valid) return 0;
    for (uint32_t start = 0; start < g_pool_model.count && hits < input->cap; start++) {
        if (!model_match_at(start)) continue;
        g_expected[hits] = g_pool_model.starts[start];
        hits++;
    }
    return hits;
}

static void put_point(uint32_t point, uint32_t length, char *out) {
    unsigned char bytes[4];
    static const unsigned char marks[5] = {0, 0, 0xC0, 0xE0, 0xF0};
    uint32_t rest = point;
    for (uint32_t index = length - 1u; index > 0; index--) {
        bytes[index] = (unsigned char)(0x80u | (rest & 0x3Fu));
        rest >>= 6;
    }
    bytes[0] = length == 1u ? (unsigned char)rest : (unsigned char)(marks[length] | rest);
    memcpy(out, bytes, length);
}

static void require_fold_matches_model(core_str_t pool) {
    uint32_t written = 0;
    char expected[16];
    bool folded = textfind_fold(pool, g_folded, sizeof g_folded, &written);
    require(folded == g_pool_model.valid);
    if (!folded) return;
    require(written == pool.len);
    for (uint32_t index = 0; index < g_pool_model.count; index++) {
        uint32_t start = g_pool_model.starts[index];
        uint32_t length = g_pool_model.starts[index + 1u] - start;
        put_point(point_folded(g_pool_model.points[index]), length, expected);
        require(memcmp(g_folded + start, expected, length) == 0);
    }
}

static void require_search_matches_model(const fuzz_case *input) {
    uint32_t expected = model_hits(input);
    uint32_t hits = textfind_all(input->pool, input->needle, g_offsets, input->cap);
    require(hits == expected);
    require(hits == 0 || memcmp(g_offsets, g_expected, hits * sizeof g_offsets[0]) == 0);
    require(textfind_contains(input->pool, input->needle) == (model_hits(&(fuzz_case){input->needle, input->pool, 1}) == 1u));
}

static void require_pos_agrees(const fuzz_case *input) {
    if (input->pool.len > POS_HAY_MAX || input->needle.len == 0) return;
    if (!g_pool_model.valid || !g_needle_model.valid) return;
    require(items_fold_contains(input->pool, input->needle) == textfind_contains(input->pool, input->needle));
}

static fuzz_case case_read(const uint8_t *data, size_t size) {
    fuzz_case input;
    size_t rest = size - HEADER_BYTES;
    size_t needle = (size_t)data[0] | ((size_t)(data[1] & 1u) << 8);
    needle = needle < rest ? needle : rest;
    input.cap = ((uint32_t)data[2] << 8 | data[3]) % CAP_SPREAD;
    input.needle = (core_str_t){(const char *)data + HEADER_BYTES, needle};
    input.pool = (core_str_t){(const char *)data + HEADER_BYTES + needle, rest - needle};
    return input;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_case input;
    if (size < HEADER_BYTES || size > INPUT_MAX) return 0;
    input = case_read(data, size);
    model_read(input.pool, &g_pool_model);
    model_read(input.needle, &g_needle_model);
    require_fold_matches_model(input.pool);
    require_search_matches_model(&input);
    require_pos_agrees(&input);
    return 0;
}
