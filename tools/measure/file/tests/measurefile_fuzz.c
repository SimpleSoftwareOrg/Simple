#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/measure/file/tests/measurekit.h"

enum { FUZZ_STEPS = 96, FUZZ_WORD = 3, FUZZ_ACTIONS = 11, FUZZ_PAYLOAD = 512 };

static measurekit_run run;
static unsigned char payload[FUZZ_PAYLOAD];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void fuzz_name(const uint8_t *data, size_t size) {
    char name[] = "m-20260101T120000-12.raw";
    char again[MEASUREFILE_NAME_MOST + 1];
    core_buf_t into;
    int64_t at_ms = 0;
    uint32_t start = 0;
    for (size_t index = 0; index + 1u < size && index < 6u; index += 2u) name[data[index] % (sizeof name - 1u)] = (char)data[index + 1u];
    (void)core_buf_init(&into, again, sizeof again);
    if (!measurefile_name_read(core_str_from_cstr(name), &at_ms, &start)) return;
    require(measurefile_name_write(&into, at_ms, start) && strcmp(name, again) == 0);
}

static void fuzz_record(const uint8_t *word, const uint8_t *data, size_t size) {
    ev_head head = {.len = word[1] % (FUZZ_PAYLOAD / 2) * 2u, .kind = (uint16_t)(MEASUREFILE_FIRST_KIND + word[2] % 13u), .seq = run.number + word[2] % 4u};
    memset(payload, 0, sizeof payload);
    memcpy(payload, data, size < sizeof payload ? size : sizeof payload);
    measurekit_say(&run, &head, payload);
    run.number = run.file.number;
}

static void fuzz_fault(uint32_t amount) {
    static const simfs_fault_kind_t kinds[] = {SIMFS_FAULT_FSYNC_IO, SIMFS_FAULT_RENAME_IO, SIMFS_FAULT_TORN_APPEND, SIMFS_FAULT_CRASH, SIMFS_FAULT_NO_SPACE};
    measurekit_fault(kinds[amount % 5u], amount % 5u == 4u ? amount : 1u + amount / 5u % 16u);
}

static void fuzz_time(uint32_t action, uint32_t amount) {
    if (action == 0u) measurefile_turn(&run.file, run.file.now_ms + (int64_t)amount * MEASUREKIT_MINUTE_MS);
    if (action == 1u) measurefile_turn(&run.file, run.file.now_ms + (int64_t)amount * 10);
    if (action == 2u) measurefile_turn(&run.file, run.file.now_ms - (int64_t)amount * MEASUREKIT_SECOND_MS);
    if (action == 3u) measurefile_close(&run.file);
}

static void fuzz_say(uint32_t action, uint32_t amount) {
    uint32_t count = action == 2u ? amount % 128u : 0u;
    if (action == 0u) measurekit_source(&run, 1u + amount % 80u, 1);
    if (action == 1u) measurekit_step(&run, 1u + amount % 80u);
    for (uint32_t index = 0; index < count; index++) measurekit_machine(&run, MEASUREKIT_OWN);
}

static void fuzz_step(const uint8_t *word, const uint8_t *data, size_t size) {
    uint32_t amount = word[1] + 256u * word[2];
    uint32_t action = word[0] % FUZZ_ACTIONS;
    uint32_t removed = measurekit_removed();
    if (action == 0u) fuzz_fault(amount);
    if (action == 1u) measurekit_fault(SIMFS_FAULT_NONE, 0);
    if (action == 2u) measurekit_free(amount);
    if (action == 3u) fuzz_record(word, data, size);
    if (action >= 4u && action < 8u) fuzz_time(action - 4u, amount);
    if (action >= 8u) fuzz_say(action - 8u, amount);
    require(measurekit_removed() - removed <= 6u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    ports_kfs_t folder = measurekit_folder();
    fuzz_name(data, size);
    measurekit_put("m-20250601T100000-1.rav", "other");
    measurekit_put("events.raw", "other");
    measurekit_remember();
    measurekit_open(&run, folder, measurekit_noon());
    measurekit_source(&run, MEASUREKIT_OWN, 1);
    for (size_t place = 0; place + FUZZ_WORD <= size && place < (size_t)FUZZ_STEPS * FUZZ_WORD; place += FUZZ_WORD) {
        fuzz_step(data + place, data, size);
    }
    require(measurekit_unchanged());
    require(measurekit_read(folder, 1).wrong == 0u);
    require(measurekit_removed() > 0u || measurekit_balanced(&run, folder));
    return 0;
}
