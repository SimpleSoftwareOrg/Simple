#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/hwheat.h"
#include "tools/hwmeter/hwnet.h"

static const uint8_t *fuzz_data;
static size_t fuzz_size;
static size_t fuzz_half;
static hwnet_shot fuzz_before;
static hwnet_shot fuzz_after;
static hwdisk_shot fuzz_disks;
static hwheat fuzz_heat;
static hwline fuzz_line;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwnet_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static int64_t hwnet_fuzz_text(void *ctx, const char *path, char *into, size_t capacity) {
    size_t skipped = strcmp(path, "/proc/net/dev") == 0 ? fuzz_half : strlen(path) % (fuzz_size + 1u);
    size_t length = fuzz_size - skipped < capacity ? fuzz_size - skipped : capacity;
    (void)ctx;
    if (length > 0u) {
        memcpy(into, fuzz_data + skipped, length);
    }
    return length == 0u ? -1 : (int64_t)length;
}

static const hwread_ops fuzz_ops = {.read_text = hwnet_fuzz_text};
static hwread fuzz_reader = {.ops = &fuzz_ops};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_data = data;
    fuzz_size = size;
    fuzz_half = 0;
    memset(&fuzz_heat, 0, sizeof fuzz_heat);
    fuzz_disks.folder[0].has_disk = true;
    hwnet_read(&fuzz_reader, &fuzz_before);
    fuzz_half = size % 3u == 0u ? size / 2u : 0u;
    hwnet_read(&fuzz_reader, &fuzz_after);
    hwheat_read(&fuzz_reader, &fuzz_disks, 0, &fuzz_heat);
    memset(fuzz_line.value, UINT8_MAX, sizeof fuzz_line.value);
    fuzz_line.span_ms = 1u + (uint32_t)(size % 5000u);
    hwnet_fill(&fuzz_before, &fuzz_after, &fuzz_line);
    hwheat_fill(&fuzz_heat, &fuzz_line);
    for (size_t column = 0; column < HWLINE_VALUES; column++) {
        hwnet_fuzz_require(fuzz_line.value[column] >= HWLINE_UNKNOWN);
    }
    hwnet_fuzz_require((fuzz_line.value[HWLINE_NET_IN_KIB] < 0) == (fuzz_line.value[HWLINE_NET_OUT_KIB] < 0));
    return 0;
}
