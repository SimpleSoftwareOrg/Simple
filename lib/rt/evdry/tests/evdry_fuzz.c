#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evdry/evdry.h"
#include "lib/rt/evdry/tests/evdry_demo.h"
#include "lib/rt/evdry/tests/evdry_kit.h"

static evdry_kit_room fuzz_room;
static evdry_report fuzz_report;
static rawfile_record fuzz_record;
static unsigned char fuzz_before[EVDRY_KIT_VIEW_BYTES];
static unsigned char fuzz_payload[128];
static unsigned char fuzz_rec[256];

static uint64_t read_u64(const uint8_t *data, size_t size, size_t offset, uint64_t fallback) {
    uint64_t value = fallback;
    if (offset + sizeof value <= size) memcpy(&value, data + offset, sizeof value);
    return value;
}

static void fuzz_try(const uint8_t *data, size_t size) {
    evstep_area area = {.bytes = fuzz_room.area, .used = 0, .cap = sizeof fuzz_room.area};
    evstep_result result;
    uint32_t len = (uint32_t)(size > sizeof fuzz_payload ? sizeof fuzz_payload : size);
    uint16_t kind = data[0] % 2 == 0 ? EVDRY_DEMO_DESK_ASK : (uint16_t)(EV_SCOPE_KINDS + (data[1] % 8));
    evstep_input input = {.system = 0, .stored = (data[2] & 1) != 0,
                          .head = {.len = len, .kind = kind, .seq = read_u64(data, size, 3, 1), .time_us = 10},
                          .payload = fuzz_payload};
    if (len > 0) memcpy(fuzz_payload, data, len);
    memset(fuzz_room.area, 0, sizeof fuzz_room.area);
    memcpy(fuzz_before, evdry_kit_true(&fuzz_room), sizeof fuzz_before);
    (void)evdry_try(&fuzz_room.dry, &input, &area, &result);
    if (memcmp(fuzz_before, evdry_kit_true(&fuzz_room), sizeof fuzz_before) != 0) __builtin_trap();
}

static void fuzz_take(const uint8_t *data, size_t size) {
    evdry_kit_event spec = {.system = (uint16_t)(data[2] % 3), .payload = fuzz_payload};
    uint32_t payload_len = (uint32_t)(data[1] % 32);
    uint64_t seq = data[3] % 4 == 0 ? evdry_next_seq(&fuzz_room.dry) : read_u64(data, size, 4, 0);
    uint16_t kind = data[4] % 2 == 0 ? EVDRY_DEMO_DESK_ASK : (uint16_t)(EV_SCOPE_KINDS + (data[5] % 8));
    uint32_t len;
    uint64_t seq_before = evdry_next_seq(&fuzz_room.dry);
    if (payload_len > size) payload_len = (uint32_t)size;
    memcpy(fuzz_payload, data, payload_len);
    spec.head = (ev_head){.len = payload_len, .kind = kind, .seq = seq, .time_us = 10};
    len = evdry_kit_seal_event(fuzz_rec, sizeof fuzz_rec, &spec);
    if (len == 0 || !evdry_kit_parse(fuzz_rec, len, &fuzz_record)) return;
    memcpy(fuzz_before, evdry_kit_true(&fuzz_room), sizeof fuzz_before);
    if (evdry_take(&fuzz_room.dry, &fuzz_record) != EVDRY_OK) {
        if (evdry_next_seq(&fuzz_room.dry) != seq_before) __builtin_trap();
        if (memcmp(fuzz_before, evdry_kit_true(&fuzz_room), sizeof fuzz_before) != 0) __builtin_trap();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    evdry_kit_opts opts = {.system = &evdry_demo_kiosk, .system_index = 0, .check_states = true};
    if (size < 8) return 0;
    if (evdry_kit_open_copy(&fuzz_room, &opts, &fuzz_report) != EVDRY_OK) __builtin_trap();
    if ((data[0] & 1) == 0) {
        fuzz_try(data, size);
    } else {
        fuzz_take(data, size);
    }
    evdry_kit_close(&fuzz_room);
    return 0;
}
