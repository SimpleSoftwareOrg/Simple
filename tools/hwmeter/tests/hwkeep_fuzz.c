#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/tests/hwfolder.h"

enum { FUZZ_STEPS = 48, FUZZ_WORD = 3, FUZZ_KINDS = 8 };

static hwfolder_run fuzz_run;
static char fuzz_name[HWNAME_LENGTH + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwkeep_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void hwkeep_fuzz_name(core_str_t name) {
    core_buf_t into;
    int64_t at_ms = 0;
    (void)core_buf_init(&into, fuzz_name, sizeof fuzz_name);
    if (hwname_read(name, HWNAME_SECONDS, &at_ms)) {
        hwkeep_fuzz_require(hwname_write(&into, HWNAME_SECONDS, at_ms) && core_str_eq(name, core_buf_str(&into)));
    }
}

static void hwkeep_fuzz_times(const uint8_t *data, size_t size) {
    static const char pattern[] = "hw1s-20260101T120000000.csv";
    core_buf_t into;
    int64_t at_ms = 0;
    memcpy(fuzz_name, data, size < sizeof at_ms ? size : sizeof at_ms);
    memcpy(&at_ms, fuzz_name, sizeof at_ms);
    (void)core_buf_init(&into, fuzz_name, sizeof fuzz_name);
    if (hwname_write(&into, HWNAME_SECONDS, at_ms)) {
        int64_t again = -1;
        hwkeep_fuzz_require(hwname_read(core_buf_str(&into), HWNAME_SECONDS, &again) && again == at_ms);
    }
    memcpy(fuzz_name, pattern, sizeof pattern);
    for (size_t index = 0; index + 1u < size && index < sizeof at_ms; index += 2u) {
        fuzz_name[data[index] % HWNAME_LENGTH] = (char)data[index + 1u];
    }
    hwkeep_fuzz_name((core_str_t){fuzz_name, HWNAME_LENGTH});
}

static int64_t hwkeep_fuzz_step(const uint8_t *word, int64_t at_ms) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_NO_SPACE, SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_TORN_APPEND, SIMFS_FAULT_CRASH, SIMFS_FAULT_NONE};
    uint32_t kind = word[0] % FUZZ_KINDS;
    uint32_t amount = word[1] + 256u * word[2];
    if (kind < sizeof kinds / sizeof kinds[0]) {
        uint64_t small = kind == 1u || kind == 3u ? 1u + amount % 16u : amount;
        hwfolder_fault(kinds[kind], small);
    } else if (kind == FUZZ_KINDS - 1) {
        hwfolder_free(amount % 2u == 0u ? 0u : UINT64_MAX);
    }
    at_ms += kind % 2u == 0u ? 1000 : (int64_t)amount * 100;
    hwfolder_add(&fuzz_run, at_ms, 1000);
    return at_ms;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int64_t at_ms = HWFOLDER_START_S * INT64_C(1000);
    memset(fuzz_name, 0, sizeof fuzz_name);
    hwkeep_fuzz_name((core_str_t){(const char *)data, size});
    hwkeep_fuzz_times(data, size);
    hwfolder_begin(&fuzz_run, hwfolder_open());
    for (size_t place = 0; place + FUZZ_WORD <= size && place < (size_t)FUZZ_STEPS * FUZZ_WORD; place += FUZZ_WORD) {
        at_ms = hwkeep_fuzz_step(data + place, at_ms);
    }
    (void)hwkeep_flush(&fuzz_run.keep);
    hwkeep_fuzz_require(hwfolder_balanced(&fuzz_run));
    return 0;
}
