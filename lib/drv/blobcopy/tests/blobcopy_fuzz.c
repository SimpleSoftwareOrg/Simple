#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/blobcopy/tests/blobcopy_kit.h"
#include "lib/fmt/sha256/sha256.h"

enum {
    FUZZ_FILES = 6,
    FUZZ_EVENTS = 12,
    FUZZ_ACTS = 14,
    FUZZ_OPS_MOST = 64,
    FUZZ_JUMP_MS = 70000,
    FUZZ_SETTLE_ROUNDS = 1224
};

static const size_t fuzz_sizes[FUZZ_FILES] = {0u, 1u, 3968u, 5000u, 70000u, 200000u};

static unsigned char fuzz_digests[FUZZ_FILES][LISTFRAME_DIGEST_BYTES];
static unsigned char fuzz_buf[200000u];
static listframe fuzz_frame;
static unsigned char fuzz_wire[LISTFRAME_MOST_BYTES];
static ports_kfs_dirent_t fuzz_entries[16];
static bool fuzz_lead_has[FUZZ_FILES];
static bool fuzz_copy_looked;
static uint64_t fuzz_disk_steps[2];
static bool fuzz_cache_ready;
static unsigned char fuzz_cache_digests[FUZZ_FILES][LISTFRAME_DIGEST_BYTES];
static char fuzz_cache_names[FUZZ_FILES][65];
static unsigned char fuzz_cache_data[FUZZ_FILES][200000u];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_check_disk(uint32_t folder, bool force) {
    simfs_t *sim = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[folder];
    uint64_t steps = simfs_steps(sim);
    ports_kfs_t disk = simfs_port(sim);
    char after[65];
    uint32_t after_len = 0;
    bool more = true;
    if (!force && steps == fuzz_disk_steps[folder]) return;
    fuzz_disk_steps[folder] = steps;
    while (more) {
        uint32_t count = 0;
        if (disk.ops->list(disk.ctx, (core_str_t){after, after_len}, (ports_kfs_page_t){fuzz_entries, 16u, &count, &more}) != PORTS_KFS_OK) return;
        for (uint32_t index = 0; index < count; index++) {
            size_t got = 0;
            unsigned char hash[LISTFRAME_DIGEST_BYTES];
            char hex[65];
            const core_str_t name = {fuzz_entries[index].name, fuzz_entries[index].name_len};
            fuzz_require(disk.ops->read_all(disk.ctx, name, (ports_room_t){fuzz_buf, sizeof fuzz_buf}, &got) == PORTS_KFS_OK);
            fuzz_require(sha256_of(fuzz_buf, got, hash));
            blobcopy_kit_hex(hex, hash);
            fuzz_require(name.len == 64u && memcmp(name.ptr, hex, 64u) == 0);
        }
        if (count == 0u) return;
        after_len = fuzz_entries[count - 1u].name_len;
        memcpy(after, fuzz_entries[count - 1u].name, after_len);
    }
}

static uint64_t fuzz_expected_limit(void) {
    uint64_t limit = BLOBCOPY_KIT_PLACE_FIRST + (uint64_t)FUZZ_EVENTS * BLOBCOPY_KIT_PLACE_STEP;
    for (uint32_t index = 0; index < FUZZ_EVENTS; index++) {
        uint32_t file_id = index % FUZZ_FILES;
        uint32_t folder = (index % 2u == 0u) ? BLOBCOPY_KIT_DOCS : BLOBCOPY_KIT_PROGS;
        uint64_t place = BLOBCOPY_KIT_PLACE_FIRST + (uint64_t)index * BLOBCOPY_KIT_PLACE_STEP;
        if (!blobcopy_kit_has(BLOBCOPY_KIT_COPY, folder, fuzz_digests[file_id]) && place < limit) limit = place;
    }
    return limit;
}

static void fuzz_judge(bool force) {
    uint64_t complete = blobcopy_complete(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE);
    fuzz_check_disk(BLOBCOPY_KIT_DOCS, force);
    fuzz_check_disk(BLOBCOPY_KIT_PROGS, force);
    if (!fuzz_copy_looked) {
        fuzz_require(complete == 0u);
        return;
    }
    fuzz_require(complete <= fuzz_expected_limit());
}

static void fuzz_put_lead(uint32_t file_id) {
    ports_kfs_t disk = simfs_port(&blobcopy_kit_world.sides[BLOBCOPY_KIT_LEAD].disks[BLOBCOPY_KIT_DOCS]);
    fuzz_require(disk.ops->replace(disk.ctx, core_str_from_cstr(fuzz_cache_names[file_id]),
            (ports_bytes_t){fuzz_cache_data[file_id], fuzz_sizes[file_id]}, 0600u) == PORTS_KFS_OK);
    fuzz_lead_has[file_id] = true;
}

static void fuzz_prepare_cache(void) {
    if (fuzz_cache_ready) return;
    for (uint32_t index = 0; index < FUZZ_FILES; index++) {
        blobcopy_kit_fill(fuzz_cache_data[index], fuzz_sizes[index], index + 1u);
        fuzz_require(sha256_of(fuzz_cache_data[index], fuzz_sizes[index], fuzz_cache_digests[index]));
        blobcopy_kit_hex(fuzz_cache_names[index], fuzz_cache_digests[index]);
    }
    fuzz_cache_ready = true;
}

static void fuzz_setup(void) {
    fuzz_prepare_cache();
    blobcopy_kit_reset();
    fuzz_disk_steps[0] = UINT64_MAX;
    fuzz_disk_steps[1] = UINT64_MAX;
    for (uint32_t index = 0; index < FUZZ_FILES; index++) {
        memcpy(fuzz_digests[index], fuzz_cache_digests[index], LISTFRAME_DIGEST_BYTES);
        fuzz_put_lead(index);
    }
    for (uint32_t index = 0; index < FUZZ_EVENTS; index++) {
        uint32_t file_id = index % FUZZ_FILES;
        if (index % 2u == 0u) {
            (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, fuzz_digests[file_id], fuzz_sizes[file_id], IO_STORED_OK);
        } else {
            (void)blobcopy_kit_add_alt(BLOBCOPY_KIT_LIST_ONE, fuzz_digests[file_id]);
        }
    }
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    fuzz_copy_looked = true;
}

static void fuzz_toggle_lead(uint8_t pick) {
    uint32_t file_id = (pick / FUZZ_ACTS) % FUZZ_FILES;
    if (fuzz_lead_has[file_id]) {
        (void)blobcopy_kit_remove(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, fuzz_digests[file_id]);
        fuzz_lead_has[file_id] = false;
    } else {
        fuzz_put_lead(file_id);
    }
}

static void fuzz_die_and_revive(uint8_t pick) {
    uint32_t disk_id = pick % BLOBCOPY_KIT_DISKS;
    uint64_t step = (pick / BLOBCOPY_KIT_DISKS) % 8u + 1u;
    simfs_t *disk = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[disk_id];
    simfs_fault_t die = {SIMFS_FAULT_DIE, step};
    simfs_fault_t clear = {SIMFS_FAULT_NONE, 0u};
    (void)simfs_fault(disk, &die);
    blobcopy_kit_round();
    (void)simfs_revive(disk);
    (void)simfs_fault(disk, &clear);
    fuzz_require(blobcopy_kit_restart(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_ROOM_BYTES));
    (void)blobcopy_source(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE, 1u);
    fuzz_copy_looked = false;
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    fuzz_copy_looked = true;
}

static void fuzz_send_frame(uint8_t byte) {
    uint32_t file_id = byte % FUZZ_FILES;
    uint32_t length = 0;
    uint64_t begin = ((uint64_t)(byte >> 3u) & 3u) * 3968u;
    memset(&fuzz_frame, 0, sizeof fuzz_frame);
    if ((byte & 128u) != 0u) {
        fuzz_frame.kind = LISTFRAME_ASK;
        memcpy(fuzz_frame.body.ask.digest, fuzz_digests[file_id], LISTFRAME_DIGEST_BYTES);
        fuzz_frame.body.ask.begin = begin;
    } else {
        uint64_t whole = (byte & 64u) != 0u ? fuzz_sizes[file_id] : 0u;
        uint32_t count = (whole > 0u && begin < whole) ? 1u : 0u;
        fuzz_frame.kind = LISTFRAME_PART;
        memcpy(fuzz_frame.body.part.digest, fuzz_digests[file_id], LISTFRAME_DIGEST_BYTES);
        fuzz_frame.body.part.whole = count > 0u ? whole : 0u;
        fuzz_frame.body.part.begin = count > 0u ? begin : 0u;
        fuzz_frame.count = count;
        fuzz_frame.bytes = fuzz_buf;
    }
    if (listframe_write(fuzz_wire, &length, &fuzz_frame) != LISTFRAME_OK) return;
    if (listframe_read(fuzz_wire, length, &fuzz_frame) != LISTFRAME_OK) return;
    blobcopy_frame(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, 1u, &fuzz_frame);
}

static void fuzz_fault_act(uint32_t act) {
    if (act == 0u) blobcopy_kit_round();
    if (act == 1u) blobcopy_kit_world.lose_next_part = true;
    if (act == 2u) blobcopy_kit_world.double_next_part = true;
    if (act == 3u) blobcopy_kit_world.change_next_part = true;
    if (act == 4u) blobcopy_kit_world.cut = true;
    if (act == 5u) blobcopy_kit_world.cut = false;
    if (act == 6u) blobcopy_kit_world.now_ms += 500u;
    if (act == 7u) blobcopy_kit_world.now_ms += 10000u;
}

static void fuzz_state_act(uint32_t act, uint8_t byte) {
    if (act == 8u) fuzz_toggle_lead(byte);
    if (act == 9u) fuzz_die_and_revive(byte);
    if (act == 10u) (void)blobcopy_source(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_NOBODY);
    if (act == 11u) (void)blobcopy_source(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE, 1u);
    if (act >= 12u) fuzz_send_frame(byte);
}

static void fuzz_act(uint8_t byte) {
    uint32_t act = byte % FUZZ_ACTS;
    if (act < 8u) fuzz_fault_act(act);
    if (act >= 8u) fuzz_state_act(act, byte);
}

static bool fuzz_all_settled(const blobcopy *copy, uint64_t end) {
    if (blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE) != end) return false;
    if (blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, NULL, 0u) != 0u) return false;
    if (!blobcopy_kit_empty_disk(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PARTS)) return false;
    for (uint32_t index = 0; index < BLOBCOPY_AT_ONCE; index++) {
        if (copy->transfers[index].runs) return false;
    }
    return true;
}

static void fuzz_settle(const blobcopy *copy, uint64_t end) {
    for (uint32_t index = 0; index < FUZZ_SETTLE_ROUNDS; index++) {
        if (fuzz_all_settled(copy, end)) return;
        blobcopy_kit_round();
    }
}

static void fuzz_clear_copy_disks(void) {
    simfs_fault_t clear = {SIMFS_FAULT_NONE, 0u};
    for (uint32_t disk_id = 0; disk_id < BLOBCOPY_KIT_DISKS; disk_id++) {
        simfs_t *disk = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[disk_id];
        (void)simfs_revive(disk);
        (void)simfs_fault(disk, &clear);
    }
}

static void fuzz_finish(void) {
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    uint64_t end = BLOBCOPY_KIT_PLACE_FIRST + (uint64_t)FUZZ_EVENTS * BLOBCOPY_KIT_PLACE_STEP;
    blobcopy_kit_world.cut = false;
    blobcopy_kit_world.lose_next_part = false;
    blobcopy_kit_world.double_next_part = false;
    blobcopy_kit_world.change_next_part = false;
    fuzz_clear_copy_disks();
    for (uint32_t index = 0; index < FUZZ_FILES; index++) {
        fuzz_put_lead(index);
    }
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, 1u);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    fuzz_copy_looked = true;
    blobcopy_kit_round();
    blobcopy_kit_world.now_ms += FUZZ_JUMP_MS;
    fuzz_settle(copy, end);
    blobcopy_kit_world.now_ms += FUZZ_JUMP_MS;
    fuzz_settle(copy, end);
    fuzz_judge(true);
    fuzz_require(blobcopy_complete(copy, BLOBCOPY_KIT_LIST_ONE) == end);
    fuzz_require(blobcopy_missing(copy, BLOBCOPY_KIT_LIST_ONE, NULL, 0u) == 0u);
    fuzz_require(blobcopy_kit_empty_disk(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PARTS));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t limit = size > FUZZ_OPS_MOST ? FUZZ_OPS_MOST : size;
    fuzz_setup();
    for (size_t index = 0; index < limit; index++) {
        fuzz_act(data[index]);
        fuzz_judge(false);
    }
    fuzz_finish();
    return 0;
}
