#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwread.h"

enum { FUZZ_FILE_MAX = 96 };

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
} fuzz_input;

static fuzz_input fuzz_rest;
static hwread fuzz_reader;
static hwlevel_set fuzz_set;
static hwshot fuzz_shot;

static const char *const fuzz_lines[] = {
    "max\n", "max 100000\n", "200000 100000\n", "1073741824\n", "0\n", "0-1\n", "1\n", "0::/work/probe\n", "0::/\n",
    "cpu  9 9 9 9 9 9 9 9 9 9\ncpu0 1 1 1 1 1 1 1 1 1 1\ncpu1 1 1 1 1 1 1 1 1 1 1\nintr 1\n",
    "MemTotal: 900 kB\nMemAvailable: 300 kB\nActive(file): 5 kB\nInactive(file): 5 kB\nSReclaimable: 5 kB\nShmem: 7 kB\n",
    "SwapTotal: 0 kB\nSwapFree: 0 kB\n",
    "active_file 4096\ninactive_file 4096\nslab_reclaimable 4096\nshmem 4096\n",
    "usage_usec 77\nnr_periods 5\nnr_throttled 2\n",
    "some avg10=0.00 avg60=0.00 avg300=0.00 total=5\n",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwread_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t hwread_fuzz_byte(void) {
    uint8_t byte = 0;
    if (fuzz_rest.size > 0u) {
        byte = fuzz_rest.data[0];
        fuzz_rest.data++;
        fuzz_rest.size--;
    }
    return byte;
}

static int64_t hwread_fuzz_text(void *ctx, const char *path, char *into, size_t capacity) {
    uint8_t kind = hwread_fuzz_byte();
    size_t length = kind % FUZZ_FILE_MAX;
    (void)ctx;
    hwread_fuzz_require(strlen(path) < HWREAD_PATH_MAX && capacity == HWREAD_TEXT_MAX);
    if (kind < sizeof fuzz_lines / sizeof fuzz_lines[0]) {
        length = strlen(fuzz_lines[kind]);
        memcpy(into, fuzz_lines[kind], length);
        return (int64_t)length;
    }
    if (kind > 240u) {
        return kind > 250u ? -EACCES : -ENOENT;
    }
    length = length < fuzz_rest.size ? length : fuzz_rest.size;
    memcpy(into, fuzz_rest.data, length);
    fuzz_rest.data += length;
    fuzz_rest.size -= length;
    return (int64_t)length;
}

static void hwread_fuzz_group(const hwread_group *group) {
    for (size_t index = 0; index < HWREAD_VALUES; index++) {
        hwread_fuzz_require(group->value[index] >= HWLINE_UNKNOWN);
    }
    hwread_fuzz_require(group->value[HWREAD_MEM_USE] != INT64_MAX && group->value[HWREAD_SWAP_USE] != INT64_MAX);
}

static void hwread_fuzz_known(void) {
    uint32_t bits = 0;
    for (uint32_t cpu = 0; cpu < KERNKEYS_CPUS_MAX; cpu++) {
        bits += (fuzz_shot.threads.word[cpu / 64u] >> (cpu % 64u)) & 1u;
    }
    hwread_fuzz_require(bits == fuzz_shot.threads.count);
    hwread_fuzz_require(fuzz_shot.levels == fuzz_set.groups + 1u && fuzz_shot.levels <= HWLEVEL_MAX && fuzz_shot.whole < fuzz_shot.levels);
    for (uint32_t index = 0; index < fuzz_shot.levels; index++) {
        hwread_fuzz_group(&fuzz_shot.level[index]);
    }
    for (uint32_t index = 0; index < fuzz_shot.givens; index++) {
        hwread_fuzz_group(&fuzz_shot.given[index]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const hwread_ops ops = {.read_text = hwread_fuzz_text};
    static const char *const given[] = {"/", "/work/box", "/work/box,/else", "/work/probe"};
    core_str_t paths = core_str_from_cstr(given[size % 4u]);
    fuzz_rest = (fuzz_input){data, size};
    fuzz_reader.ops = &ops;
    (void)hwlevel_find((core_str_t){(const char *)data, size}, (core_str_t){(const char *)data, size}, &fuzz_set);
    if (hwread_levels(&fuzz_reader, paths, &fuzz_set) == HWLEVEL_OK) {
        hwread_shot(&fuzz_reader, &fuzz_set, &fuzz_shot);
        hwread_fuzz_known();
    }
    return 0;
}
