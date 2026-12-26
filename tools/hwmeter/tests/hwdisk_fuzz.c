#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwdisk.h"

enum { FUZZ_PARTS = 4 };

static const uint8_t *fuzz_part[FUZZ_PARTS];
static size_t fuzz_size;
static uint32_t fuzz_shift;
static hwdisk_shot fuzz_before;
static hwdisk_shot fuzz_after;
static hwline fuzz_line;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwdisk_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static int64_t hwdisk_fuzz_text(void *ctx, const char *path, char *into, size_t capacity) {
    uint32_t part = strcmp(path, "/proc/diskstats") == 0 ? 0u : strstr(path, "io.stat") != NULL ? 1u : 2u;
    size_t length = fuzz_size < capacity ? fuzz_size : capacity;
    (void)ctx;
    if (part == 2u && (path[strlen(path) - 1u] + (int)fuzz_shift) % 3 == 0) {
        return -1;
    }
    if (length > 0u) {
        memcpy(into, fuzz_part[(part + 2u * fuzz_shift) % FUZZ_PARTS], length);
    }
    return (int64_t)length;
}

static bool hwdisk_fuzz_space(void *ctx, const char *path, hwspace *space) {
    (void)ctx;
    *space = (hwspace){path[1], 1, {8, path[1] == 'a' ? 0u : 1u}};
    return true;
}

static const hwread_ops fuzz_ops = {hwdisk_fuzz_text, hwdisk_fuzz_space};
static hwread fuzz_reader = {.ops = &fuzz_ops};
static hwlevel_set fuzz_set = {.given = {{"/a", 2}, {"/b", 2}}, .givens = 2};
static const hwdisk_folders fuzz_folders = {{"/a", "/b"}, 2};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_size = size / FUZZ_PARTS;
    for (size_t part = 0; part < FUZZ_PARTS; part++) {
        fuzz_part[part] = data + part * fuzz_size;
    }
    fuzz_shift = 0;
    hwdisk_read(&fuzz_reader, &fuzz_set, &fuzz_folders, &fuzz_before);
    fuzz_shift = (uint32_t)(size % 2u);
    hwdisk_read(&fuzz_reader, &fuzz_set, &fuzz_folders, &fuzz_after);
    memset(fuzz_line.value, UINT8_MAX, sizeof fuzz_line.value);
    fuzz_line.span_ms = 1u + (uint32_t)(size % 5000u);
    hwdisk_fill(&fuzz_before, &fuzz_after, &fuzz_line);
    for (size_t column = 0; column < HWLINE_VALUES; column++) {
        hwdisk_fuzz_require(fuzz_line.value[column] >= HWLINE_UNKNOWN);
    }
    hwdisk_fuzz_require(fuzz_line.value[HWLINE_DISK0_BUSY] <= 1000 && fuzz_line.value[HWLINE_DISK0_SIZE_KIB] == 'a');
    return 0;
}
