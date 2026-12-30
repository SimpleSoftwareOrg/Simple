#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtake/tests/evtake_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static evtake_kit fuzz_kit;
static evtake_snapshot base_snap;
static evtake_snapshot run_snap;
static evtake_snapshot refold_snap;
static _Alignas(8) unsigned char base_bytes[EVTAKE_KIT_AREA_BYTES];
static bool ready;

static void require(bool holds) {
    if (!holds) abort();
}

static void ensure_ready(void) {
    if (ready) return;
    require(evtake_kit_open(&fuzz_kit, &evtake_app));
    ready = true;
}

static void prepare_input(uint8_t selector) {
    evtake_desk_ask ask = {.key = 13u + selector, .amount = 7, .mode = EVTAKE_ASK_BOTH, .note_bytes = 5};
    evtake_desk_batch batch = {.key = selector, .lines = EVTAKE_BATCH_LINES, .replies = selector % 3u};
    unsigned char tail[5] = {'a', 'b', 'c', 'd', 'e'};
    if (selector % 4u < 2u) evtake_kit_ask(&fuzz_kit, &ask, tail);
    else evtake_kit_batch(&fuzz_kit, &batch);
}

static uint32_t prepare_step(uint8_t selector) {
    uint32_t len;
    evplan_clear_states(&fuzz_kit.plan, EVTAKE_FRONT);
    evplan_clear_states(&fuzz_kit.plan, EVTAKE_TALLY);
    evtake_kit_reset_area(&fuzz_kit);
    prepare_input(selector);
    evtake_kit_save(&fuzz_kit, &base_snap);
    require(evtake_kit_run(&fuzz_kit) == EVSTEP_DONE);
    len = fuzz_kit.step_result.bytes;
    memcpy(base_bytes, fuzz_kit.area.bytes, len);
    evtake_kit_save(&fuzz_kit, &run_snap);
    evtake_kit_restore(&fuzz_kit, &base_snap);
    return len;
}

static void apply_mutations(uint32_t len, const uint8_t *data, size_t size) {
    size_t cursor = 2;
    while (cursor + 2 < size) {
        uint32_t offset = ((uint32_t)data[cursor] | ((uint32_t)data[cursor + 1] << 8)) % len;
        fuzz_kit.incoming[offset] ^= data[cursor + 2];
        cursor += 3;
    }
}

static void reseal_all(uint32_t len) {
    uint32_t offset = 0;
    while (offset + RAWFILE_FRAME_BYTES <= len) {
        uint32_t size = 0;
        memcpy(&size, fuzz_kit.incoming + offset + 4, sizeof size);
        if (size < RAWFILE_FRAME_BYTES || size % EV_ALIGN != 0 || size > len - offset) return;
        (void)rawfile_seal(fuzz_kit.incoming + offset, size);
        offset += size;
    }
}

static void fold_from_bytes(const unsigned char *bytes, uint32_t len) {
    uint32_t offset = 0;
    evplan_clear_states(&fuzz_kit.plan, EVTAKE_FRONT);
    evplan_clear_states(&fuzz_kit.plan, EVTAKE_TALLY);
    while (offset < len) {
        rawfile_record record;
        ev_head head;
        const evplan_kind *row;
        require(rawfile_parse(bytes + offset, len - offset, offset, &record));
        row = evplan_kind_of(&fuzz_kit.plan, EVTAKE_FRONT, record.head.kind);
        require(row != NULL);
        require(evcat_layout(row->entry, record.payload, record.head.len) == EVCAT_VALID);
        require(evcat_values(row->entry, record.payload, record.head.len) == EVCAT_VALID);
        head = evstep_head_of(&record);
        evstep_fold(&fuzz_kit.plan, EVTAKE_FRONT, &head, record.payload);
        offset += record.size;
    }
}

static void verify_refold(void) {
    evtake_kit_save(&fuzz_kit, &refold_snap);
    fold_from_bytes(fuzz_kit.area.bytes, fuzz_kit.area.used);
    require(evtake_kit_same(&fuzz_kit, &refold_snap));
}

static void check_unresealed(uint32_t len, const uint8_t *data, size_t size) {
    evtake_rc result;
    memcpy(fuzz_kit.incoming, base_bytes, len);
    apply_mutations(len, data, size);
    evtake_kit_restore(&fuzz_kit, &base_snap);
    result = evtake_kit_take(&fuzz_kit, fuzz_kit.incoming, len, &fuzz_kit.report);
    require(evtake_kit_guards_hold(&fuzz_kit));
    if (result != EVTAKE_OK) {
        require(evtake_kit_same(&fuzz_kit, &base_snap));
        return;
    }
    if (memcmp(fuzz_kit.incoming, base_bytes, len) == 0) {
        require(evtake_kit_same(&fuzz_kit, &run_snap));
        return;
    }
    verify_refold();
}

static void check_resealed(uint32_t len, const uint8_t *data, size_t size) {
    evtake_rc result;
    uint32_t taken_len = len;
    if ((data[1] & 1u) != 0 && size > 3 && len > 0) taken_len = (uint32_t)(data[2] % (len + 1u));
    memcpy(fuzz_kit.incoming, base_bytes, len);
    apply_mutations(len, data, size);
    reseal_all(len);
    evtake_kit_restore(&fuzz_kit, &base_snap);
    result = evtake_kit_take(&fuzz_kit, fuzz_kit.incoming, taken_len, &fuzz_kit.report);
    require(evtake_kit_guards_hold(&fuzz_kit));
    if (result != EVTAKE_OK) {
        require(evtake_kit_same(&fuzz_kit, &base_snap));
        return;
    }
    verify_refold();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t len;
    if (size < 2) return 0;
    ensure_ready();
    len = prepare_step(data[0]);
    check_unresealed(len, data, size);
    check_resealed(len, data, size);
    return 0;
}
