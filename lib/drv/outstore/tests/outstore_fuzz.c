#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/outstore/tests/outstore_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    CONTENTS = 8,
    MAX_CONTENT = 59,
    OPS_MOST = 64,
    OP_BYTES = 3,
    OP_KINDS = 6
};

typedef struct fuzz_state {
    uint64_t limits[OUTBOOK_PLACES];
    uint64_t now_s;
    bool known[CONTENTS];
    bool pinned_after_open[OUTSTORE_KIT_PROGRAMS][CONTENTS];
    uint8_t data[CONTENTS][MAX_CONTENT];
    size_t lens[CONTENTS];
    outindex_digest digests[CONTENTS];
} fuzz_state;

static fuzz_state state;

static void require(bool holds) {
    if (!holds) abort();
}

static void init_contents(void) {
    for (size_t item = 0; item < CONTENTS; item++) {
        state.lens[item] = 1u + ((item * 7u + 3u) % MAX_CONTENT);
        memset(state.data[item], (int)('a' + item), state.lens[item]);
        state.digests[item] = outstore_kit_digest(state.data[item], state.lens[item]);
    }
}

static void check_opened(size_t program, size_t item) {
    int32_t descriptor = -1;
    const outstore_rc said = outstore_open(outstore_kit_store(program), &state.digests[item], &descriptor);
    if (said == OUTSTORE_OK) {
        const outbook_place place = descriptor == 100 ? OUTBOOK_MEMORY : OUTBOOK_DISK;
        uint8_t buf[MAX_CONTENT];
        const size_t got = outstore_kit_read_raw(place, &state.digests[item], buf, sizeof buf);
        require(got == state.lens[item] && memcmp(buf, state.data[item], got) == 0);
        return;
    }
    require(!state.pinned_after_open[program][item]);
    require(said == OUTSTORE_MISSING || said == OUTSTORE_FAILED);
}

static void check_invariants(void) {
    for (size_t program = 0; program < OUTSTORE_KIT_PROGRAMS; program++) {
        for (size_t item = 0; item < CONTENTS; item++) check_opened(program, item);
    }
}

static bool item_is_pinned(size_t item) {
    for (size_t program = 0; program < OUTSTORE_KIT_PROGRAMS; program++) {
        if (state.pinned_after_open[program][item]) return true;
    }
    return false;
}

static void check_item_settled(size_t item, bool check_rows, uint64_t held[OUTBOOK_PLACES], bool *any_pin) {
    const bool in_mem = outstore_kit_has(OUTBOOK_MEMORY, &state.digests[item]);
    const bool in_disk = outstore_kit_has(OUTBOOK_DISK, &state.digests[item]);
    require(!(in_mem && in_disk));
    if (in_mem) held[OUTBOOK_MEMORY] += state.lens[item];
    if (in_disk) held[OUTBOOK_DISK] += state.lens[item];
    if (check_rows) {
        outindex_result found;
        if (outstore_kit_row_found(0, &state.digests[item], &found)) require(in_mem || in_disk);
    }
    if (item_is_pinned(item)) *any_pin = true;
}

static void check_after_settle(const outstore_report *report, outstore_rc said) {
    bool any_pin = false;
    uint64_t held[OUTBOOK_PLACES] = {0u, 0u};
    const bool clean = said == OUTSTORE_OK && !report->disk_full;
    for (size_t item = 0; item < CONTENTS; item++) check_item_settled(item, clean, held, &any_pin);
    if (clean && !any_pin) {
        require(held[OUTBOOK_MEMORY] <= state.limits[OUTBOOK_MEMORY]);
        require(held[OUTBOOK_DISK] <= state.limits[OUTBOOK_DISK]);
    }
}

static void do_put(size_t program, size_t item, uint8_t extra) {
    const outstore_owner owner = {
        .workspace = 1u + (extra & 1u),
        .edit = extra,
        .hour = (uint32_t)(state.now_s / OUTSTORE_HOUR_S),
        .pinned = (extra & 2u) != 0u,
    };
    outindex_digest digest;
    const outstore_rc said =
        outstore_put(outstore_kit_store(program), (core_str_t){(const char *)state.data[item], state.lens[item]}, &owner, &digest);
    if (said == OUTSTORE_OK) {
        require(outstore_kit_digest_eq(&digest, &state.digests[item]));
        state.known[item] = true;
        if (owner.pinned) state.pinned_after_open[program][item] = true;
    }
}

static void do_pin_open(size_t program, size_t item) {
    if (outstore_pin(outstore_kit_store(program), &state.digests[item], 1u) != OUTSTORE_OK) return;
    int32_t descriptor = -1;
    if (outstore_open(outstore_kit_store(program), &state.digests[item], &descriptor) == OUTSTORE_OK) {
        state.pinned_after_open[program][item] = true;
    } else {
        (void)outstore_unpin(outstore_kit_store(program), &state.digests[item], 1u);
    }
}

static void do_step(const uint8_t *bytes) {
    const size_t program = (bytes[0] / OP_KINDS) % OUTSTORE_KIT_PROGRAMS;
    const uint8_t kind = bytes[0] % OP_KINDS;
    const size_t item = bytes[1] % CONTENTS;
    const uint8_t extra = bytes[2];
    if (kind == 0u) {
        do_put(program, item, extra);
    } else if (kind == 1u) {
        (void)outstore_note(outstore_kit_store(program), NULL, 0u);
    } else if (kind == 2u) {
        do_pin_open(program, item);
    } else if (kind == 3u) {
        outstore_report report;
        const outstore_round round = {.now_s = state.now_s, .ended = NULL, .ended_count = 0u};
        const outstore_rc said = outstore_settle(outstore_kit_store(program), &round, &report);
        check_after_settle(&report, said);
    } else if (kind == 4u) {
        state.now_s += (uint64_t)(extra % 20u) * OUTSTORE_HOUR_S;
    } else {
        const uint32_t folder = extra % OUTSTORE_KIT_FOLDERS;
        (void)outstore_kit_fault(folder, SIMFS_FAULT_DIE, 1u + (extra % 6u));
        do_put(program, item, 0u);
        outstore_kit_revive(program);
        memset(state.pinned_after_open[program], 0, sizeof state.pinned_after_open[program]);
    }
    check_invariants();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2u + OP_BYTES) return 0;
    state = (fuzz_state){0};
    state.limits[OUTBOOK_MEMORY] = (uint64_t)(data[0] % 5u) * 60u;
    state.limits[OUTBOOK_DISK] = (uint64_t)(data[1] % 5u) * 60u;
    state.now_s = (uint64_t)OUTSTORE_KIT_HOUR * OUTSTORE_HOUR_S;
    init_contents();
    outstore_kit_reset();
    (void)outstore_kit_init_store(0, state.limits[0], state.limits[1]);
    (void)outstore_kit_init_store(1, state.limits[0], state.limits[1]);
    size_t offset = 2u;
    for (size_t step = 0; step < OPS_MOST && offset + OP_BYTES <= size; step++) {
        do_step(data + offset);
        offset += OP_BYTES;
    }
    return 0;
}
