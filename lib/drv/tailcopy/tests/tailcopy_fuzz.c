#include <stdlib.h>
#include <string.h>

#include "lib/drv/tailcopy/tests/tailcopy_kit.h"

enum {
    FUZZ_SET = TAILCOPY_KIT_SET_BASE,
    FUZZ_COPIES = TAILCOPY_KIT_COPIES,
    FUZZ_NAMES = 6,
    FUZZ_ROUNDS = 24,
    FUZZ_ACTS = 12,
    FUZZ_MASK = (1u << 1) | (1u << 2) | (1u << 3),
    FUZZ_BODY = 64
};

static const char *const fuzz_names[FUZZ_NAMES] = {
    "sessions/1/f0", "sessions/1/f1", "sessions/2/f0",
    "sessions/2/f1", "sessions/3/f0", "sessions/3/f1",
};
static const char *const fuzz_paths[FUZZ_NAMES] = {"f0", "f1", "f0", "f1", "f0", "f1"};
static const uint32_t fuzz_owners[FUZZ_NAMES] = {1u, 1u, 2u, 2u, 3u, 3u};

static tailcopy_kit_world fuzz_world;
static unsigned char fuzz_raw[LISTFRAME_MOST_BYTES];
static unsigned char fuzz_data[FUZZ_BODY];
static unsigned char fuzz_inject_buf[FUZZ_BODY];
static unsigned char fuzz_orig_buf[FUZZ_BODY];
static unsigned char fuzz_copy_buf[FUZZ_BODY];
static listframe fuzz_frame;
static bool fuzz_dropped[FUZZ_NAMES];
static uint32_t fuzz_dropper[FUZZ_NAMES];
static bool fuzz_orig_live[FUZZ_NAMES];
static uint64_t fuzz_conn_ms[3][3];
static bool fuzz_has_conn[3][3];

static const uint8_t *in_ptr;
static size_t in_size;
static size_t in_pos;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static uint8_t fuzz_next(void) { return in_pos < in_size ? in_ptr[in_pos++] : 0u; }

static uint32_t fuzz_peer_of(uint32_t mach) { return (mach % 3u) + 1u; }

static uint32_t fuzz_newest_gen(tailcopy_kit_disk *disk, core_str_t name, uint32_t out[2]) {
    tailcopy_spot spot = {.path = name, .folder = FUZZ_COPIES};
    (void)tailcopy_kit_sys.newest(disk, &spot, out);
    return out[0];
}

static const tailcopy_drop_row *fuzz_find_drop(const tailcopy *copy, core_str_t name) {
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) {
        const tailcopy_drop_row *row = &copy->drops[idx];
        if (row->state != TAILCOPY_NO_DROP && core_str_eq((core_str_t){row->name, row->length}, name)) return row;
    }
    return NULL;
}

static uint32_t fuzz_format_gen(char out[TAILCOPY_NAME_MOST + 16], core_str_t name, uint32_t gen) {
    char rev[12];
    uint32_t rlen = 0;
    uint32_t len = name.len & UINT32_MAX;
    memcpy(out, name.ptr, len);
    out[len] = '~';
    len++;
    while (gen > 0u) {
        rev[rlen] = (char)('0' + ((gen % 10u) & 0x0fu));
        rlen++;
        gen /= 10u;
    }
    for (uint32_t idx = 0; idx < rlen; idx++) {
        out[len] = rev[rlen - 1u - idx];
        len++;
    }
    out[len] = '\0';
    return len;
}

static void fuzz_mark_conn(uint32_t first, uint32_t second, bool online) {
    uint32_t idx = first - 1u;
    uint32_t other = second - 1u;
    fuzz_has_conn[idx][other] = online;
    fuzz_has_conn[other][idx] = online;
    fuzz_conn_ms[idx][other] = fuzz_world.now_ms;
    fuzz_conn_ms[other][idx] = fuzz_world.now_ms;
}

static void fuzz_heal_all(void) {
    for (uint32_t first = 1u; first <= 3u; first++) {
        for (uint32_t second = first + 1u; second <= 3u; second++) {
            tailcopy_kit_cut(&fuzz_world, first, second, false);
            fuzz_mark_conn(first, second, true);
        }
    }
    tailcopy_kit_connect_all(&fuzz_world);
}

static void fuzz_refollow_owner(uint32_t mach) {
    uint32_t idx = mach - 1u;
    (void)tailcopy_into(&fuzz_world.copies[idx], fuzz_peer_of(mach));
    for (uint32_t item = 0; item < FUZZ_NAMES; item++) {
        if (fuzz_owners[item] == mach && fuzz_orig_live[item] && !fuzz_dropped[item]) {
            (void)tailcopy_follow(&fuzz_world.copies[idx], 0u, core_str_from_cstr(fuzz_paths[item]));
        }
    }
}

static void fuzz_write_orig(uint32_t idx, bool replace) {
    uint32_t owner = fuzz_owners[idx] - 1u;
    uint32_t len = (fuzz_next() % (FUZZ_BODY - 1u)) + 1u;
    tailcopy_kit_blob blob = {fuzz_data, len};
    if (fuzz_dropped[idx]) return;
    memset(fuzz_data, 'a' + (int)(idx + (replace ? 6u : 0u)), len);
    if (replace) (void)tailcopy_kit_replace(&fuzz_world.disks[owner], FUZZ_SET, core_str_from_cstr(fuzz_paths[idx]), blob);
    else (void)tailcopy_kit_put(&fuzz_world.disks[owner], FUZZ_SET, core_str_from_cstr(fuzz_paths[idx]), blob);
    fuzz_orig_live[idx] = true;
    (void)tailcopy_follow(&fuzz_world.copies[owner], 0u, core_str_from_cstr(fuzz_paths[idx]));
}

static void fuzz_inject(uint32_t idx) {
    uint32_t owner = fuzz_owners[idx];
    uint32_t peer = fuzz_peer_of(owner);
    uint32_t gen = (fuzz_next() % 9u) + 1u;
    uint32_t raw_len = 0;
    uint32_t from = owner;
    uint32_t into = peer;
    memset(&fuzz_frame, 0, sizeof fuzz_frame);
    fuzz_frame.name = core_str_from_cstr(fuzz_names[idx]);
    if ((fuzz_next() & 1u) == 0u) {
        fuzz_frame.kind = LISTFRAME_TAIL;
        fuzz_frame.bytes = fuzz_inject_buf;
        fuzz_frame.count = 1u;
        fuzz_frame.body.tail.generation = gen;
        fuzz_frame.body.tail.whole = 1u;
    } else {
        uint16_t choices[4] = {LISTFRAME_TAIL_BEHIND, LISTFRAME_TAIL_FULL, LISTFRAME_TAIL_DROPPED, LISTFRAME_TAIL_DIFFERS};
        from = peer;
        into = owner;
        fuzz_frame.kind = LISTFRAME_TAIL_AT;
        fuzz_frame.body.tail_at.generation = gen;
        fuzz_frame.body.tail_at.answer = choices[fuzz_next() % 4u];
    }
    if (listframe_write(fuzz_raw, &raw_len, &fuzz_frame) == LISTFRAME_OK && listframe_read(fuzz_raw, raw_len, &fuzz_frame) == LISTFRAME_OK) {
        tailcopy_frame(&fuzz_world.copies[into - 1u], from, &fuzz_frame, fuzz_world.now_ms);
    }
}

static void fuzz_act_file(uint8_t act, uint32_t idx) {
    uint32_t owner = fuzz_owners[idx] - 1u;
    core_str_t path = core_str_from_cstr(fuzz_paths[idx]);
    if (act == 0u) fuzz_write_orig(idx, false);
    else if (act == 1u) fuzz_write_orig(idx, true);
    else if (act == 2u && !fuzz_dropped[idx]) (void)tailcopy_kit_cut_file(&fuzz_world.disks[owner], FUZZ_SET, path, fuzz_next() % 16u);
    else if (act == 3u) {
        (void)tailcopy_kit_erase(&fuzz_world.disks[owner], FUZZ_SET, path);
        fuzz_orig_live[idx] = false;
    } else if (act == 4u) tailcopy_kit_pass(&fuzz_world, 100u);
    else tailcopy_kit_pass(&fuzz_world, 5000u);
}

static void fuzz_act_world(uint8_t act, uint32_t idx) {
    uint32_t mach = (fuzz_next() % 3u) + 1u;
    if (act == 6u) {
        tailcopy_kit_jump(&fuzz_world, 3600000u);
    } else if (act == 7u) {
        uint32_t other = fuzz_peer_of(mach);
        tailcopy_kit_cut(&fuzz_world, mach, other, true);
        fuzz_mark_conn(mach, other, false);
    } else if (act == 8u) {
        fuzz_heal_all();
    } else if (act == 9u) {
        if ((fuzz_next() & 1u) == 0u) tailcopy_kit_revive(&fuzz_world.disks[mach - 1u]);
        (void)tailcopy_kit_start(&fuzz_world, mach);
        fuzz_refollow_owner(mach);
        tailcopy_kit_connect_all(&fuzz_world);
    } else if (act == 10u) {
        if (!fuzz_dropped[idx] && tailcopy_drop(&fuzz_world.copies[mach - 1u], core_str_from_cstr(fuzz_names[idx]), fuzz_world.now_ms) == TAILCOPY_OK) {
            fuzz_dropped[idx] = true;
            fuzz_orig_live[idx] = false;
            fuzz_dropper[idx] = mach;
        }
    } else {
        fuzz_inject(idx);
    }
}

static bool fuzz_no_file_on(uint32_t mach, uint32_t idx) {
    uint32_t found[2] = {0, 0};
    core_str_t name = core_str_from_cstr(fuzz_names[idx]);
    if (fuzz_owners[idx] == mach && tailcopy_kit_has(&fuzz_world.disks[mach - 1u], FUZZ_SET, core_str_from_cstr(fuzz_paths[idx]))) return false;
    return fuzz_newest_gen(&fuzz_world.disks[mach - 1u], name, found) == 0u;
}

static bool fuzz_peer_ready(uint32_t dropper, uint32_t peer) {
    uint32_t first = dropper - 1u;
    uint32_t second = peer - 1u;
    return fuzz_has_conn[first][second] && fuzz_world.now_ms - fuzz_conn_ms[first][second] >= 1000u;
}

static void fuzz_check_drop_one(uint32_t idx) {
    uint32_t dropper = fuzz_dropper[idx];
    core_str_t name = core_str_from_cstr(fuzz_names[idx]);
    const tailcopy_drop_row *row = fuzz_find_drop(&fuzz_world.copies[dropper - 1u], name);
    if (row == NULL) {
        fuzz_dropped[idx] = false;
        return;
    }
    if (row->here == 1u) fuzz_require(fuzz_no_file_on(dropper, idx));
    for (uint32_t peer = 1u; peer <= 3u; peer++) {
        bool has_note;
        if (peer == dropper || (row->waits & (1u << peer)) != 0u || !fuzz_peer_ready(dropper, peer)) continue;
        has_note = fuzz_find_drop(&fuzz_world.copies[peer - 1u], name) != NULL;
        if (row->state == TAILCOPY_DROP_OPEN || has_note) fuzz_require(fuzz_no_file_on(peer, idx));
    }
}

static void fuzz_check_drops(void) {
    fuzz_require(!fuzz_world.judge_bad && !fuzz_world.write_bad);
    for (uint32_t idx = 0; idx < FUZZ_NAMES; idx++) {
        if (fuzz_dropped[idx]) {
            fuzz_check_drop_one(idx);
        } else if (fuzz_orig_live[idx]) {
            fuzz_require(tailcopy_kit_has(&fuzz_world.disks[fuzz_owners[idx] - 1u], FUZZ_SET, core_str_from_cstr(fuzz_paths[idx])));
        }
    }
}

static int64_t fuzz_read_gen(tailcopy_kit_disk *disk, core_str_t name, uint32_t gen, unsigned char out[FUZZ_BODY]) {
    char room[TAILCOPY_NAME_MOST + 16];
    uint32_t len = fuzz_format_gen(room, name, gen);
    tailcopy_spot spot = {.path = {room, len}, .folder = FUZZ_COPIES};
    tailcopy_piece piece = {.place = 0, .bytes = out, .count = FUZZ_BODY};
    return tailcopy_kit_sys.read(disk, &spot, &piece);
}

static void fuzz_check_copy_pair(uint32_t idx, uint32_t mach, int64_t orig_len) {
    core_str_t name = core_str_from_cstr(fuzz_names[idx]);
    uint32_t found[2] = {0, 0};
    uint32_t top = fuzz_newest_gen(&fuzz_world.disks[mach], name, found);
    int64_t copy_len;
    if (top == 0u) return;
    copy_len = fuzz_read_gen(&fuzz_world.disks[mach], name, top, fuzz_copy_buf);
    fuzz_require(copy_len >= 0 && copy_len <= orig_len);
    fuzz_require(copy_len == 0 || memcmp(fuzz_orig_buf, fuzz_copy_buf, (size_t)copy_len) == 0);
    if (found[1] != 0u) {
        int64_t old_len = fuzz_read_gen(&fuzz_world.disks[mach], name, found[1], fuzz_copy_buf);
        fuzz_require(old_len > copy_len);
    }
}

static void fuzz_check_end(void) {
    fuzz_heal_all();
    for (uint32_t mach = 1u; mach <= 3u; mach++) fuzz_refollow_owner(mach);
    tailcopy_kit_pass(&fuzz_world, 60000u);
    fuzz_check_drops();
    for (uint32_t idx = 0; idx < FUZZ_NAMES; idx++) {
        uint32_t owner = fuzz_owners[idx] - 1u;
        tailcopy_spot orig = {.path = core_str_from_cstr(fuzz_paths[idx]), .folder = FUZZ_SET};
        tailcopy_piece piece = {.place = 0, .bytes = fuzz_orig_buf, .count = FUZZ_BODY};
        int64_t orig_len;
        if (fuzz_dropped[idx]) continue;
        orig_len = tailcopy_kit_sys.read(&fuzz_world.disks[owner], &orig, &piece);
        if (orig_len <= 0) continue;
        for (uint32_t mach = 0; mach < 3u; mach++) fuzz_check_copy_pair(idx, mach, orig_len);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    in_ptr = data;
    in_size = size;
    in_pos = 0;
    memset(fuzz_dropped, 0, sizeof fuzz_dropped);
    memset(fuzz_orig_live, 0, sizeof fuzz_orig_live);
    tailcopy_kit_reset(&fuzz_world, FUZZ_MASK);
    fuzz_heal_all();
    for (uint32_t mach = 1u; mach <= 3u; mach++) (void)tailcopy_into(&fuzz_world.copies[mach - 1u], fuzz_peer_of(mach));
    memset(fuzz_data, 'z', sizeof fuzz_data);
    memset(fuzz_inject_buf, 'z', sizeof fuzz_inject_buf);
    for (uint32_t round = 0; round < FUZZ_ROUNDS && in_pos < in_size; round++) {
        uint8_t act = fuzz_next() % FUZZ_ACTS;
        uint32_t idx = fuzz_next() % FUZZ_NAMES;
        if (act < 6u) fuzz_act_file(act, idx);
        else fuzz_act_world(act, idx);
        fuzz_check_drops();
    }
    fuzz_check_end();
    return 0;
}
