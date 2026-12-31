#include "lib/drv/blobcopy/tests/blobcopy_kit.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum {
    NIBBLE_BITS = 4,
    NIBBLE_MASK = 0x0F,
    FILE_MODE_DOCS = 0600,
    FILE_MODE_PROGS = 0700,
    SEED_MUL = 7,
    BYTE_MASK = 255
};

static const char kit_hex_digits[] = "0123456789abcdef";

blobcopy_kit blobcopy_kit_world;

static unsigned char kit_scratch[BLOBCOPY_KIT_MAX_FILE];
static unsigned char kit_wire_copy[LISTFRAME_MOST_BYTES];
static listframe kit_frame;
static listframe kit_mod_frame;

void blobcopy_kit_hex(char out[65], const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    for (uint32_t index = 0; index < LISTFRAME_DIGEST_BYTES; index++) {
        out[2u * index] = kit_hex_digits[digest[index] >> NIBBLE_BITS];
        out[2u * index + 1u] = kit_hex_digits[digest[index] & NIBBLE_MASK];
    }
    out[64] = '\0';
}

void blobcopy_kit_put_u64(unsigned char *into, uint64_t value) {
    for (uint32_t index = 0; index < 8u; index++) {
        into[index] = (value >> (8u * index)) & UINT8_MAX;
    }
}

void blobcopy_kit_rows(blobcopy_row rows[3]) {
    rows[0] = (blobcopy_row){
        BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_KIT_IO_SYS, BLOBCOPY_KIT_BLOB_KIND,
        offsetof(io_blob_stored, hash), offsetof(io_blob_stored, bytes), BLOBCOPY_KIT_DOCS, FILE_MODE_DOCS
    };
    rows[1] = (blobcopy_row){
        BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_KIT_ALT_SYS, BLOBCOPY_KIT_ALT_KIND,
        0u, BLOBCOPY_NO_SIZE, BLOBCOPY_KIT_PROGS, FILE_MODE_PROGS
    };
    rows[2] = (blobcopy_row){
        BLOBCOPY_KIT_LIST_TWO, BLOBCOPY_KIT_IO_SYS, BLOBCOPY_KIT_BLOB_KIND,
        offsetof(io_blob_stored, hash), offsetof(io_blob_stored, bytes), BLOBCOPY_KIT_DOCS, FILE_MODE_DOCS
    };
}

static bool kit_made_again(void *context, uint16_t system, uint16_t kind) {
    const blobcopy_kit_side *side = context;
    return side->made_again_blob && system == BLOBCOPY_KIT_IO_SYS && kind == BLOBCOPY_KIT_BLOB_KIND;
}

static void kit_tell(void *context, blobcopy_says what, const blobcopy_file *file) {
    const blobcopy_kit_side *side = context;
    uint32_t slot = blobcopy_kit_world.told_count;
    if (slot >= BLOBCOPY_KIT_TOLD) return;
    blobcopy_kit_world.told[slot] = (blobcopy_kit_told){side->side, what, file->place};
    blobcopy_kit_world.told_count = slot + 1u;
}

static bool kit_change_part(const listframe *orig, unsigned char *into, uint32_t *length) {
    static unsigned char bytes[LISTFRAME_PIECE_BYTES];
    kit_mod_frame = *orig;
    if (orig->count > 0u) {
        uint32_t where = orig->count > 5u ? 5u : 0u;
        memcpy(bytes, orig->bytes, orig->count);
        bytes[where] ^= 1u;
        kit_mod_frame.bytes = bytes;
    }
    return listframe_write(into, length, &kit_mod_frame) == LISTFRAME_OK;
}

static void kit_record_ask(uint32_t side, const listframe *frame) {
    if (blobcopy_kit_world.ask_count >= BLOBCOPY_KIT_ASKS) return;
    blobcopy_kit_ask_log *slot = &blobcopy_kit_world.asks[blobcopy_kit_world.ask_count++];
    slot->side = side;
    slot->begin = frame->body.ask.begin;
    memcpy(slot->digest, frame->body.ask.digest, LISTFRAME_DIGEST_BYTES);
}

static bool kit_drop_part(void) {
    if (blobcopy_kit_world.lose_next_part) {
        blobcopy_kit_world.lose_next_part = false;
        return true;
    }
    if (blobcopy_kit_world.lose_part > 0u && blobcopy_kit_world.part_seen == blobcopy_kit_world.lose_part) {
        blobcopy_kit_world.lose_part = 0u;
        return true;
    }
    return false;
}

static bool kit_want_change(void) {
    if (blobcopy_kit_world.change_always) return true;
    if (blobcopy_kit_world.change_next_part) {
        blobcopy_kit_world.change_next_part = false;
        return true;
    }
    if (blobcopy_kit_world.change_part > 0u && blobcopy_kit_world.part_seen == blobcopy_kit_world.change_part) {
        blobcopy_kit_world.change_part = 0u;
        return true;
    }
    return false;
}

static void kit_deliver_part(uint32_t sender, uint32_t peer, const listframe *frame) {
    uint32_t length = 0;
    blobcopy_kit_world.parts_sent++;
    blobcopy_kit_world.part_bytes_sent += frame->count;
    blobcopy_kit_world.part_seen++;
    if (blobcopy_kit_world.cut || kit_drop_part()) return;
    if (kit_want_change() && kit_change_part(frame, kit_wire_copy, &length)) {
        if (listframe_read(kit_wire_copy, length, &kit_mod_frame) != LISTFRAME_OK) {
            blobcopy_kit_world.bad_frames++;
            return;
        }
        blobcopy_frame(&blobcopy_kit_world.sides[peer].copy, sender + 1u, &kit_mod_frame);
        return;
    }
    blobcopy_frame(&blobcopy_kit_world.sides[peer].copy, sender + 1u, frame);
    if (blobcopy_kit_world.double_all || blobcopy_kit_world.double_next_part) {
        blobcopy_kit_world.double_next_part = false;
        blobcopy_frame(&blobcopy_kit_world.sides[peer].copy, sender + 1u, frame);
    }
}

static bool kit_send(void *context, uint32_t machine, const unsigned char *frame, uint32_t length) {
    const blobcopy_kit_side *side = context;
    uint32_t peer = machine - 1u;
    if (peer >= BLOBCOPY_KIT_SIDES || listframe_read(frame, length, &kit_frame) != LISTFRAME_OK) {
        blobcopy_kit_world.bad_frames++;
        return false;
    }
    blobcopy_kit_world.frames_sent++;
    if (kit_frame.kind == LISTFRAME_PART) {
        kit_deliver_part(side->side, peer, &kit_frame);
        return true;
    }
    if (kit_frame.kind == LISTFRAME_ASK) kit_record_ask(side->side, &kit_frame);
    if (blobcopy_kit_world.cut) return true;
    blobcopy_frame(&blobcopy_kit_world.sides[peer].copy, side->side + 1u, &kit_frame);
    if (blobcopy_kit_world.double_all) {
        blobcopy_frame(&blobcopy_kit_world.sides[peer].copy, side->side + 1u, &kit_frame);
    }
    return true;
}

static const blobcopy_ops kit_ops = {
    .send = kit_send,
    .tell = kit_tell,
    .made_again = kit_made_again,
};

static blobcopy_config make_kit_config(blobcopy_kit_side *side, blobcopy_row rows[3], ports_kfs_t folders[2], uint32_t lists[2]) {
    blobcopy_config config = {
        .context = side,
        .ops = &kit_ops,
        .rows = rows,
        .folders = folders,
        .lists = lists,
        .parts = simfs_port(&side->disks[BLOBCOPY_KIT_PARTS]),
        .room = side->room,
        .row_count = 3u,
        .folder_count = 2u,
        .list_count = 2u,
        .room_bytes = side->room_bytes
    };
    return config;
}

bool blobcopy_kit_restart(uint32_t side_id, uint32_t room_bytes) {
    blobcopy_kit_side *side = &blobcopy_kit_world.sides[side_id];
    blobcopy_row rows[3];
    ports_kfs_t folders[2];
    uint32_t lists[2] = {BLOBCOPY_KIT_LIST_ONE, BLOBCOPY_KIT_LIST_TWO};
    blobcopy_config config;
    side->side = side_id;
    side->room_bytes = room_bytes;
    blobcopy_kit_rows(rows);
    folders[0] = simfs_port(&side->disks[BLOBCOPY_KIT_DOCS]);
    folders[1] = simfs_port(&side->disks[BLOBCOPY_KIT_PROGS]);
    config = make_kit_config(side, rows, folders, lists);
    return blobcopy_init(&side->copy, &config);
}

static void init_side_disks(blobcopy_kit_side *side) {
    testfit_sure(simfs_init(&side->disks[BLOBCOPY_KIT_DOCS], 
        (simfs_storage){side->docs_mem, sizeof side->docs_mem}, BLOBCOPY_KIT_FILES, BLOBCOPY_KIT_DOCS_BYTES));
    testfit_sure(simfs_init(&side->disks[BLOBCOPY_KIT_PROGS], 
        (simfs_storage){side->progs_mem, sizeof side->progs_mem}, BLOBCOPY_KIT_FILES, BLOBCOPY_KIT_PROGS_BYTES));
    testfit_sure(simfs_init(&side->disks[BLOBCOPY_KIT_PARTS], 
        (simfs_storage){side->parts_mem, sizeof side->parts_mem}, BLOBCOPY_KIT_FILES, BLOBCOPY_KIT_PARTS_BYTES));
}

static void reset_world_fields(void) {
    blobcopy_kit_world.event_count = 0u;
    blobcopy_kit_world.told_count = 0u;
    blobcopy_kit_world.ask_count = 0u;
    blobcopy_kit_world.now_ms = 0u;
    blobcopy_kit_world.parts_sent = 0u;
    blobcopy_kit_world.part_bytes_sent = 0u;
    blobcopy_kit_world.frames_sent = 0u;
    blobcopy_kit_world.bad_frames = 0u;
    blobcopy_kit_world.cut = false;
    blobcopy_kit_world.lose_part = 0u;
    blobcopy_kit_world.change_part = 0u;
    blobcopy_kit_world.change_always = false;
    blobcopy_kit_world.double_all = false;
    blobcopy_kit_world.part_seen = 0u;
    blobcopy_kit_world.lose_next_part = false;
    blobcopy_kit_world.double_next_part = false;
    blobcopy_kit_world.change_next_part = false;
}

void blobcopy_kit_reset(void) {
    reset_world_fields();
    for (uint32_t side = 0; side < BLOBCOPY_KIT_SIDES; side++) {
        blobcopy_kit_world.sides[side].made_again_blob = false;
        init_side_disks(&blobcopy_kit_world.sides[side]);
        testfit_sure(blobcopy_kit_restart(side, BLOBCOPY_KIT_ROOM_BYTES));
    }
    testfit_sure(blobcopy_source(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_ONE, 1u));
    testfit_sure(blobcopy_source(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy, BLOBCOPY_KIT_LIST_TWO, 1u));
}

void blobcopy_kit_fill(unsigned char *out, size_t size, uint32_t seed) {
    for (size_t index = 0; index < size; index++) {
        out[index] = testfit_low_u8((int64_t)(index * SEED_MUL + seed));
    }
}

bool blobcopy_kit_file(uint32_t side_id, uint32_t folder, blobcopy_kit_spec spec, unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    ports_kfs_t disk = simfs_port(&blobcopy_kit_world.sides[side_id].disks[folder]);
    char name[65];
    uint16_t mode = folder == BLOBCOPY_KIT_PROGS ? FILE_MODE_PROGS : FILE_MODE_DOCS;
    if (spec.size > BLOBCOPY_KIT_MAX_FILE) return false;
    blobcopy_kit_fill(kit_scratch, spec.size, spec.seed);
    if (!sha256_of(kit_scratch, spec.size, digest)) return false;
    blobcopy_kit_hex(name, digest);
    return disk.ops->replace(disk.ctx, core_str_from_cstr(name), (ports_bytes_t){kit_scratch, spec.size}, mode) == PORTS_KFS_OK;
}

bool blobcopy_kit_has(uint32_t side_id, uint32_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    ports_kfs_t disk = simfs_port(&blobcopy_kit_world.sides[side_id].disks[folder]);
    char name[65];
    size_t size = 0;
    ports_kfs_err_t said;
    blobcopy_kit_hex(name, digest);
    said = disk.ops->read_all(disk.ctx, core_str_from_cstr(name), (ports_room_t){NULL, 0u}, &size);
    return said == PORTS_KFS_OK || said == PORTS_KFS_E_TOO_BIG;
}

bool blobcopy_kit_equal(uint32_t side_id, uint32_t folder, blobcopy_kit_spec spec, const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    ports_kfs_t disk = simfs_port(&blobcopy_kit_world.sides[side_id].disks[folder]);
    char name[65];
    size_t got = 0;
    blobcopy_kit_hex(name, digest);
    if (spec.size > BLOBCOPY_KIT_MAX_FILE) return false;
    if (disk.ops->read_all(disk.ctx, core_str_from_cstr(name), (ports_room_t){kit_scratch, spec.size}, &got) != PORTS_KFS_OK) return false;
    if (got != spec.size) return false;
    for (size_t index = 0; index < spec.size; index++) {
        if (kit_scratch[index] != ((index * SEED_MUL + spec.seed) & BYTE_MASK)) return false;
    }
    return true;
}

bool blobcopy_kit_remove(uint32_t side_id, uint32_t folder, const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    char name[65];
    blobcopy_kit_hex(name, digest);
    return simfs_remove(&blobcopy_kit_world.sides[side_id].disks[folder], core_str_from_cstr(name)) == PORTS_KFS_OK;
}

bool blobcopy_kit_empty_disk(uint32_t side_id, uint32_t disk_id) {
    ports_kfs_t disk = simfs_port(&blobcopy_kit_world.sides[side_id].disks[disk_id]);
    ports_kfs_dirent_t entries[1];
    uint32_t count = 0;
    bool more = false;
    return disk.ops->list(disk.ctx, core_str_from_cstr(""), (ports_kfs_page_t){entries, 1u, &count, &more}) == PORTS_KFS_OK && count == 0u;
}

static blobcopy_kit_record *add_record(uint32_t list, uint16_t system, uint16_t kind, uint32_t length) {
    blobcopy_kit_record *rec;
    uint32_t index = blobcopy_kit_world.event_count++;
    rec = &blobcopy_kit_world.events[index];
    memset(rec, 0, sizeof *rec);
    rec->list = list;
    rec->cluster = 1u;
    rec->writer = 7u;
    rec->system = system;
    rec->kind = kind;
    rec->length = length;
    rec->place = BLOBCOPY_KIT_PLACE_FIRST + (uint64_t)index * BLOBCOPY_KIT_PLACE_STEP;
    rec->number = (uint64_t)index + 1u;
    return rec;
}

blobcopy_kit_record *blobcopy_kit_add_plain(uint32_t list) {
    return add_record(list, 1u, 1u, 16u);
}

blobcopy_kit_record *blobcopy_kit_add_blob(uint32_t list, const unsigned char digest[LISTFRAME_DIGEST_BYTES], uint64_t bytes, uint8_t outcome) {
    blobcopy_kit_record *rec = add_record(list, BLOBCOPY_KIT_IO_SYS, BLOBCOPY_KIT_BLOB_KIND, IO_BLOB_STORED_BYTES);
    blobcopy_kit_put_u64(rec->bytes + offsetof(io_blob_stored, bytes), bytes);
    rec->bytes[offsetof(io_blob_stored, outcome)] = outcome;
    if (digest != NULL) memcpy(rec->bytes + offsetof(io_blob_stored, hash), digest, LISTFRAME_DIGEST_BYTES);
    return rec;
}

blobcopy_kit_record *blobcopy_kit_add_alt(uint32_t list, const unsigned char digest[LISTFRAME_DIGEST_BYTES]) {
    blobcopy_kit_record *rec = add_record(list, BLOBCOPY_KIT_ALT_SYS, BLOBCOPY_KIT_ALT_KIND, BLOBCOPY_KIT_ALT_BYTES);
    memcpy(rec->bytes, digest, LISTFRAME_DIGEST_BYTES);
    return rec;
}

blobcopy_rc blobcopy_kit_feed(uint32_t side_id, const blobcopy_kit_record *rec) {
    const blobcopy_event event = {
        rec->bytes, rec->place, rec->number, rec->length, rec->list, rec->cluster, rec->writer, rec->system, rec->kind
    };
    return blobcopy_look(&blobcopy_kit_world.sides[side_id].copy, &event);
}

void blobcopy_kit_walk_no_over(uint32_t side_id) {
    blobcopy *copy = &blobcopy_kit_world.sides[side_id].copy;
    for (uint32_t index = 0; index < blobcopy_kit_world.event_count; index++) {
        const blobcopy_kit_record *rec = &blobcopy_kit_world.events[index];
        testfit_sure(blobcopy_kit_feed(side_id, rec) == BLOBCOPY_OK);
        blobcopy_passed(copy, rec->list, rec->place + BLOBCOPY_KIT_PLACE_STEP);
    }
}

void blobcopy_kit_walk(uint32_t side_id) {
    blobcopy *copy = &blobcopy_kit_world.sides[side_id].copy;
    blobcopy_kit_walk_no_over(side_id);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_ONE);
    blobcopy_look_over(copy, BLOBCOPY_KIT_LIST_TWO);
}

static void turn_side(uint32_t side) {
    blobcopy *copy = &blobcopy_kit_world.sides[side].copy;
    testfit_sure(blobcopy_turn(copy, blobcopy_kit_world.now_ms, BLOBCOPY_KIT_FRAMES) <= BLOBCOPY_KIT_FRAMES);
}

void blobcopy_kit_round(void) {
    turn_side(BLOBCOPY_KIT_COPY);
    turn_side(BLOBCOPY_KIT_LEAD);
    blobcopy_kit_world.now_ms++;
}

void blobcopy_kit_rounds(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        blobcopy_kit_round();
    }
}

uint32_t blobcopy_kit_told_count(uint32_t side_id, blobcopy_says what) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < blobcopy_kit_world.told_count; index++) {
        const blobcopy_kit_told *entry = &blobcopy_kit_world.told[index];
        if (entry->side == side_id && entry->what == what) found++;
    }
    return found;
}

void blobcopy_kit_clear_stats(void) {
    blobcopy_kit_world.parts_sent = 0u;
    blobcopy_kit_world.part_bytes_sent = 0u;
    blobcopy_kit_world.frames_sent = 0u;
    blobcopy_kit_world.ask_count = 0u;
}
