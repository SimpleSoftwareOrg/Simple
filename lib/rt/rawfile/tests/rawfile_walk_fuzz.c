#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_walk_model.h"

enum { GROUPS = 96, LENGTHS = 8, CHANGES = 4 };

typedef struct walk_input {
    const uint8_t *data;
    size_t size;
    size_t where;
} walk_input;

static walk_model_image g_image;
static walk_model_answer g_expected;
static walk_model_answer g_actual;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(walk_input *input) {
    return input->where < input->size ? input->data[input->where++] : 0u;
}

static uint32_t take_wide(walk_input *input) {
    uint32_t high = take(input);
    uint32_t middle = take(input);
    return (high << 16) | (middle << 8) | take(input);
}

static void put_groups(walk_input *input) {
    static const uint32_t lengths[LENGTHS] = {0, 20, 200, 2000, 8000, 16000, 32000, 65200};
    uint32_t groups = take(input) % GROUPS;
    for (uint32_t index = 0; index < groups; index++) {
        uint32_t shape = take(input);
        if (!walk_model_group(&g_image, 1 + shape / LENGTHS % 4, lengths[shape % LENGTHS] + take(input))) return;
    }
}

static void change_bytes(walk_input *input) {
    uint32_t changes = take(input) % CHANGES;
    uint32_t body = g_image.size - RAWFILE_HEADER_BYTES;
    for (uint32_t index = 0; index < changes && body > 0; index++) {
        uint32_t offset = RAWFILE_HEADER_BYTES + take_wide(input) % body;
        g_image.bytes[offset] ^= take(input) & 0xFFu;
    }
}

static void cut_end(walk_input *input) {
    uint32_t body = g_image.size - RAWFILE_HEADER_BYTES;
    uint32_t choice = take(input) % 4;
    if (choice == 1 && body > 0) g_image.size -= take_wide(input) % body;
    if (choice == 2 && body > 256) g_image.size -= take(input);
}

static void open_image(bool read_only) {
    static rawfile file;
    static rawfile_guard guard;
    rawfile_open_args args = fixture_args(&guard, NULL);
    rawfile_opened opened;
    guard.poisoned = false;
    args.read_only = read_only;
    args.visit = walk_model_visit;
    args.context = &g_actual;
    memset(&g_actual, 0, sizeof g_actual);
    g_actual.image = &g_image;
    g_actual.result = rawfile_open(&file, &args, &opened);
    g_actual.groups = opened.groups;
    g_actual.end = opened.end;
    g_actual.torn_bytes = opened.torn_bytes;
    rawfile_close(&file);
    require(walk_model_same(&g_expected, &g_actual));
}

static void read_group_by_group(void) {
    static rawfile file;
    static rawfile_guard guard;
    static rawfile_reader reader;
    rawfile_open_args args = fixture_args(&guard, NULL);
    bool found = true;
    guard.poisoned = false;
    args.read_only = true;
    args.visit = walk_model_visit;
    args.context = &g_actual;
    memset(&g_actual, 0, sizeof g_actual);
    g_actual.image = &g_image;
    g_actual.result = rawfile_reader_open(&reader, &file, &args);
    while (g_actual.result == RAWFILE_OK && found) g_actual.result = rawfile_reader_next(&reader, g_image.size, &found);
    g_actual.groups = reader.opened.groups;
    g_actual.end = reader.start;
    g_actual.torn_bytes = reader.opened.torn_bytes;
    require(walk_model_same(&g_expected, &g_actual));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    walk_input input = {data, size, 0};
    require(walk_model_start(&g_image));
    put_groups(&input);
    change_bytes(&input);
    cut_end(&input);
    walk_model_expect(&g_image, &g_expected);
    require(fixture_start() && fixture_replace_raw(g_image.bytes, g_image.size));
    open_image(true);
    read_group_by_group();
    open_image(false);
    return 0;
}
