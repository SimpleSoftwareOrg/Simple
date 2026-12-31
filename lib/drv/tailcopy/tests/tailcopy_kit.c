#include <errno.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/tailcopy/tests/tailcopy_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_STEP_MS = 100, KIT_JUMP_MS = 60000, KIT_TURN_FRAMES = 1000, KIT_PAT_MOD = 251, KIT_PATH_MOST = TAILCOPY_NAME_MOST + 16 };

static tailcopy_kit_world *kit_active;
static listframe kit_frame;

static uint32_t kit_find(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path) {
    for (uint32_t idx = 0; idx < TAILCOPY_KIT_FILES; idx++) {
        const tailcopy_kit_file *file = &disk->files[idx];
        if (file->used && !file->removed_vis && file->folder == folder && core_str_eq((core_str_t){file->path, file->length}, path)) {
            return idx;
        }
    }
    return TAILCOPY_KIT_FILES;
}

static uint32_t kit_alloc(tailcopy_kit_disk *disk, bool pattern) {
    uint32_t start = pattern ? TAILCOPY_KIT_SLOTS : 0u;
    uint32_t end = pattern ? TAILCOPY_KIT_FILES : TAILCOPY_KIT_SLOTS;
    for (uint32_t idx = start; idx < end; idx++) {
        if (!disk->files[idx].used) return idx;
    }
    return TAILCOPY_KIT_FILES;
}

static bool kit_step(tailcopy_kit_disk *disk) {
    if (disk->dead) return false;
    disk->steps++;
    if (disk->die_at > 0u && disk->steps == disk->die_at) {
        disk->dead = true;
        return false;
    }
    return true;
}

static uint64_t kit_dev(const tailcopy_kit_disk *disk, int32_t folder) {
    return folder == TAILCOPY_KIT_COPIES ? disk->copies_dev : disk->folder_dev;
}

static void kit_init_entry(tailcopy_kit_disk *disk, uint32_t idx, const tailcopy_spot *spot, bool is_pat) {
    tailcopy_kit_file *file = &disk->files[idx];
    memset(file, 0, sizeof *file);
    file->data_slot = is_pat ? TAILCOPY_KIT_SLOTS : idx;
    memcpy(file->path, spot->path.ptr, spot->path.len);
    file->length = core_at_most_u32(spot->path.len, KIT_PATH_MOST);
    file->folder = spot->folder;
    disk->next_number++;
    file->number = disk->next_number;
    file->device = kit_dev(disk, spot->folder);
    file->used = true;
    file->plain = true;
    file->pattern = is_pat;
}

static int64_t kit_see(void *context, const tailcopy_spot *spot, tailcopy_mark *mark) {
    tailcopy_kit_disk *disk = context;
    uint32_t idx;
    if (disk->dead) return -EIO;
    if (spot->folder < 0) return -EBADF;
    if (spot->path.len == 0u) {
        *mark = (tailcopy_mark){.device = kit_dev(disk, spot->folder), .number = (uint64_t)spot->folder, .plain = false};
        return 0;
    }
    idx = kit_find(disk, spot->folder, spot->path);
    if (idx == TAILCOPY_KIT_FILES) return -ENOENT;
    *mark = (tailcopy_mark){.size = disk->files[idx].visible, .number = disk->files[idx].number,
                            .device = disk->files[idx].device, .plain = disk->files[idx].plain};
    return 0;
}

static int64_t kit_read(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece) {
    tailcopy_kit_disk *disk = context;
    uint32_t idx = kit_find(disk, spot->folder, spot->path);
    uint64_t avail;
    uint32_t want;
    if (disk->dead) return -EIO;
    if (idx == TAILCOPY_KIT_FILES) return -ENOENT;
    if (!disk->files[idx].plain) return -ELOOP;
    if (piece->place >= disk->files[idx].visible) return 0;
    avail = disk->files[idx].visible - piece->place;
    want = avail < piece->count ? (avail & UINT32_MAX) : piece->count;
    if (disk->files[idx].pattern) {
        for (uint32_t off = 0; off < want; off++) piece->bytes[off] = ((piece->place + off) % KIT_PAT_MOD) & 0xffu;
    } else {
        memcpy(piece->bytes, disk->data[disk->files[idx].data_slot] + piece->place, want);
    }
    return want;
}

static uint32_t kit_ensure_copy(tailcopy_kit_disk *disk, const tailcopy_spot *spot, uint32_t count) {
    uint32_t idx = kit_find(disk, spot->folder, spot->path);
    bool is_pat;
    if (idx < TAILCOPY_KIT_FILES) return idx;
    is_pat = count > TAILCOPY_KIT_BYTES;
    idx = kit_alloc(disk, is_pat);
    if (idx == TAILCOPY_KIT_FILES) return TAILCOPY_KIT_FILES;
    kit_init_entry(disk, idx, spot, is_pat);
    return idx;
}

static int64_t kit_append(void *context, const tailcopy_spot *spot, const tailcopy_piece *piece) {
    tailcopy_kit_disk *disk = context;
    uint32_t idx;
    if (disk->dead) return -EIO;
    idx = kit_ensure_copy(disk, spot, piece->count);
    if (idx == TAILCOPY_KIT_FILES) return -ENOSPC;
    if (!disk->files[idx].plain) return -ELOOP;
    if (disk->files[idx].visible != piece->place) return -EINVAL;
    if (!disk->files[idx].pattern && piece->place + piece->count > TAILCOPY_KIT_BYTES) return -ENOSPC;
    if (!disk->files[idx].pattern && piece->count > 0u) {
        memcpy(disk->data[disk->files[idx].data_slot] + piece->place, piece->bytes, piece->count);
    }
    disk->files[idx].visible += piece->count;
    return kit_step(disk) ? piece->count : -EIO;
}

static int64_t kit_sync(void *context, const tailcopy_spot *spot, bool fresh) {
    tailcopy_kit_disk *disk = context;
    uint32_t idx = kit_find(disk, spot->folder, spot->path);
    if (disk->dead) return -EIO;
    if (idx == TAILCOPY_KIT_FILES) return -ENOENT;
    disk->files[idx].synced = disk->files[idx].visible;
    disk->files[idx].existed_sync = disk->files[idx].existed_sync || fresh;
    return kit_step(disk) ? 0 : -EIO;
}

static int64_t kit_remove(void *context, const tailcopy_spot *spot) {
    tailcopy_kit_disk *disk = context;
    uint32_t idx = kit_find(disk, spot->folder, spot->path);
    if (disk->dead) return -EIO;
    if (idx == TAILCOPY_KIT_FILES) return -ENOENT;
    if (!disk->files[idx].plain) return -ELOOP;
    disk->files[idx].removed_vis = true;
    if (!kit_step(disk)) return -EIO;
    disk->files[idx].removed_sync = true;
    disk->files[idx].used = false;
    return kit_step(disk) ? 0 : -EIO;
}

static uint32_t kit_gen_digits(const char *path, uint32_t pos, uint32_t len) {
    uint64_t val = 0;
    uint32_t out = 0;
    if ((unsigned char)path[pos] < '1' || (unsigned char)path[pos] > '9') return 0;
    for (; pos < len; pos++) {
        unsigned char byte = (unsigned char)path[pos];
        if (byte < '0' || byte > '9') return 0;
        val = val * 10u + (byte - (unsigned char)'0');
        if (val > UINT32_MAX) return 0;
    }
    return core_narrow_u32(val, &out) ? out : 0;
}

static uint32_t kit_gen_of(const tailcopy_kit_file *file, core_str_t base) {
    uint32_t pos = 0;
    if (base.len >= file->length || !core_narrow_u32(base.len + 1u, &pos) || file->length <= pos) return 0;
    if (memcmp(file->path, base.ptr, base.len) != 0 || file->path[base.len] != '~') return 0;
    return kit_gen_digits(file->path, pos, file->length);
}

static int64_t kit_newest(void *context, const tailcopy_spot *spot, uint32_t found[2]) {
    tailcopy_kit_disk *disk = context;
    if (disk->dead) return -EIO;
    found[0] = 0;
    found[1] = 0;
    for (uint32_t idx = 0; idx < TAILCOPY_KIT_FILES; idx++) {
        const tailcopy_kit_file *file = &disk->files[idx];
        uint32_t num;
        if (!file->used || file->removed_vis || !file->plain || file->folder != spot->folder) continue;
        num = kit_gen_of(file, spot->path);
        if (num > found[0]) {
            found[1] = found[0];
            found[0] = num;
        } else if (num > found[1] && num < found[0]) {
            found[1] = num;
        }
    }
    return 0;
}

static int64_t kit_inside(void *context, int32_t inner, int32_t outer) {
    tailcopy_kit_disk *disk = context;
    if (disk->dead) return -EIO;
    return inner == TAILCOPY_KIT_COPIES && outer >= TAILCOPY_KIT_SET_BASE ? disk->inside_ab : disk->inside_ba;
}

const tailcopy_sys tailcopy_kit_sys = {
    .see = kit_see, .read = kit_read, .append = kit_append, .sync = kit_sync,
    .remove = kit_remove, .newest = kit_newest, .inside = kit_inside,
};

static uint32_t kit_put_gen(char *out, uint32_t gen) {
    static const char digits[] = "0123456789";
    char rev[12];
    uint32_t rlen = 0;
    while (gen > 0u) {
        rev[rlen] = digits[gen % 10u];
        rlen++;
        gen /= 10u;
    }
    for (uint32_t pos = 0; pos < rlen; pos++) out[pos] = rev[rlen - 1u - pos];
    return rlen;
}

static uint64_t kit_synced_gen(const tailcopy_kit_disk *disk, core_str_t name, uint32_t gen) {
    char room[KIT_PATH_MOST];
    uint32_t len = 0;
    uint32_t idx;
    if (name.len > TAILCOPY_NAME_MOST || !core_narrow_u32(name.len, &len)) return 0u;
    memcpy(room, name.ptr, len);
    room[len] = '~';
    len++;
    len += kit_put_gen(room + len, gen);
    idx = kit_find(disk, TAILCOPY_KIT_COPIES, (core_str_t){room, len});
    return idx == TAILCOPY_KIT_FILES ? 0u : disk->files[idx].synced;
}

static void kit_judge(tailcopy_kit_world *world, uint32_t from, const listframe *frame) {
    uint16_t ans = frame->body.tail_at.answer;
    if (frame->kind != LISTFRAME_TAIL_AT || frame->body.tail_at.begin == 0u) return;
    if (ans != LISTFRAME_TAIL_FITS && ans != LISTFRAME_TAIL_BEHIND && ans != LISTFRAME_TAIL_DIFFERS) return;
    if (kit_synced_gen(&world->disks[from - 1u], frame->name, frame->body.tail_at.generation) < frame->body.tail_at.begin) world->judge_bad = true;
}

static void kit_push(tailcopy_kit_world *world, uint32_t from, uint32_t into, core_str_t data) {
    uint32_t slot;
    if (world->qcount >= TAILCOPY_KIT_QUEUE) {
        world->queue_full = true;
        return;
    }
    slot = (world->qhead + world->qcount) % TAILCOPY_KIT_QUEUE;
    if (data.len > LISTFRAME_MOST_BYTES || !core_narrow_u32(data.len, &world->queue[slot].length)) {
        world->queue_full = true;
        return;
    }
    memcpy(world->queue[slot].bytes, data.ptr, data.len);
    world->queue[slot].from = from;
    world->queue[slot].into = into;
    world->qcount++;
}

static void kit_maybe_keep(tailcopy_kit_world *world, uint32_t from, uint32_t into, core_str_t data) {
    if (world->keep_kind != (uint32_t)kit_frame.kind) return;
    if (world->keep_from != 0u && world->keep_from != from) return;
    if (world->keep_data && (kit_frame.body.tail.last != 0u || kit_frame.body.tail.begin != 0u || kit_frame.count == 0u)) return;
    if (data.len > LISTFRAME_MOST_BYTES || !core_narrow_u32(data.len, &world->kept.length)) return;
    world->keep_kind = 0;
    world->keep_data = false;
    memcpy(world->kept.bytes, data.ptr, data.len);
    world->kept.from = from;
    world->kept.into = into;
    world->has_kept = true;
}

static bool kit_refuse_drop(tailcopy_kit_world *world) {
    if (kit_frame.kind != LISTFRAME_TAIL_DROP) return false;
    world->drop_seen++;
    if (world->refuse_drop == 0u || world->drop_seen != world->refuse_drop) return false;
    world->refuse_drop = 0;
    return true;
}

static bool kit_send_from(uint32_t from, uint32_t into, const unsigned char *frame, uint32_t length) {
    tailcopy_kit_world *world = kit_active;
    core_str_t data = {(const char *)frame, length};
    if (listframe_read(frame, length, &kit_frame) != LISTFRAME_OK) {
        world->write_bad = true;
        return false;
    }
    if (kit_refuse_drop(world)) return false;
    kit_judge(world, from, &kit_frame);
    if (world->on_send != NULL && world->on_send->on_send != NULL) world->on_send->on_send(from, into, &kit_frame);
    if (world->custom_send[into - 1u] || world->cut[from][into]) return true;
    kit_maybe_keep(world, from, into, data);
    kit_push(world, from, into, data);
    if (world->double_all) kit_push(world, from, into, data);
    world->sent_total++;
    return true;
}

static bool kit_send_1(void *ctx, uint32_t into, const unsigned char *frame, uint32_t len) {
    (void)ctx;
    return kit_send_from(1u, into, frame, len);
}

static bool kit_send_2(void *ctx, uint32_t into, const unsigned char *frame, uint32_t len) {
    (void)ctx;
    return kit_send_from(2u, into, frame, len);
}

static bool kit_send_3(void *ctx, uint32_t into, const unsigned char *frame, uint32_t len) {
    (void)ctx;
    return kit_send_from(3u, into, frame, len);
}

static void kit_tell(void *ctx, tailcopy_says what, core_str_t name, uint32_t machine) {
    tailcopy_kit_world *world = kit_active;
    uint32_t slot = world->told_count;
    (void)ctx;
    if (slot >= TAILCOPY_KIT_TOLD || name.len > TAILCOPY_NAME_MOST || !core_narrow_u32(name.len, &world->told[slot].length)) return;
    world->told[slot].machine = machine;
    world->told[slot].what = what;
    if (name.len > 0u) memcpy(world->told[slot].name, name.ptr, name.len);
    world->told[slot].name[name.len] = '\0';
    world->told_count++;
}

tailcopy_rc tailcopy_kit_start(tailcopy_kit_world *world, uint32_t machine) {
    static const tailcopy_ops sender_ops[TAILCOPY_KIT_MACHINES] = {
        {kit_send_1, kit_tell},
        {kit_send_2, kit_tell},
        {kit_send_3, kit_tell},
    };
    tailcopy_set set = {.name = core_str_from_cstr("sessions"), .folder = TAILCOPY_KIT_SET_BASE};
    uint32_t idx = machine - 1u;
    tailcopy_config cfg = {
        .context = world, .ops = &sender_ops[idx], .sys = &tailcopy_kit_sys,
        .sys_context = &world->disks[idx], .sets = &set, .book = simfs_port(&world->books[idx]),
        .set_count = 1u, .machine = machine, .machines = world->peers[idx], .copies = TAILCOPY_KIT_COPIES,
        .one_disk = world->one_disk[idx],
    };
    kit_active = world;
    return tailcopy_init(&world->copies[idx], &cfg, world->now_ms);
}

void tailcopy_kit_reset(tailcopy_kit_world *world, uint32_t machines_mask) {
    memset(world, 0, sizeof *world);
    kit_active = world;
    world->now_ms = 1000u;
    for (uint32_t idx = 0; idx < TAILCOPY_KIT_MACHINES; idx++) {
        world->disks[idx].folder_dev = 1u;
        world->disks[idx].copies_dev = 2u;
        world->peers[idx] = machines_mask;
        testfit_sure(simfs_init(&world->books[idx], (simfs_storage){world->storage[idx], TAILCOPY_KIT_BOOK}, 4u, 4000000u));
    }
    for (uint32_t idx = 1; idx <= TAILCOPY_KIT_MACHINES; idx++) testfit_sure(tailcopy_kit_start(world, idx) == TAILCOPY_OK);
}

void tailcopy_kit_connect_all(tailcopy_kit_world *world) {
    for (uint32_t idx = 0; idx < TAILCOPY_KIT_MACHINES; idx++) {
        for (uint32_t other = 1; other <= TAILCOPY_KIT_MACHINES; other++) {
            if (other != idx + 1u) tailcopy_connected(&world->copies[idx], other);
        }
    }
}

void tailcopy_kit_deliver(tailcopy_kit_world *world) {
    kit_active = world;
    while (world->qcount > 0u) {
        uint32_t slot = world->qhead;
        uint32_t from = world->queue[slot].from;
        uint32_t into = world->queue[slot].into;
        listframe_rc res = listframe_read(world->queue[slot].bytes, world->queue[slot].length, &kit_frame);
        world->qhead = (slot + 1u) % TAILCOPY_KIT_QUEUE;
        world->qcount--;
        if (res == LISTFRAME_OK) tailcopy_frame(&world->copies[into - 1u], from, &kit_frame, world->now_ms);
        else world->write_bad = true;
    }
}

static void kit_advance(tailcopy_kit_world *world, uint64_t span_ms, uint64_t chunk_ms) {
    uint64_t left = span_ms;
    kit_active = world;
    while (left > 0u) {
        uint64_t step = left < chunk_ms ? left : chunk_ms;
        for (uint32_t idx = 0; idx < TAILCOPY_KIT_MACHINES; idx++) {
            testfit_sure(tailcopy_turn(&world->copies[idx], world->now_ms, KIT_TURN_FRAMES) <= KIT_TURN_FRAMES);
            tailcopy_kit_deliver(world);
        }
        world->now_ms += step;
        left -= step;
    }
}

void tailcopy_kit_pass(tailcopy_kit_world *world, uint64_t span_ms) { kit_advance(world, span_ms, KIT_STEP_MS); }

void tailcopy_kit_jump(tailcopy_kit_world *world, uint64_t span_ms) { kit_advance(world, span_ms, KIT_JUMP_MS); }

void tailcopy_kit_cut(tailcopy_kit_world *world, uint32_t first, uint32_t second, bool cut) {
    world->cut[first][second] = cut;
    world->cut[second][first] = cut;
}

bool tailcopy_kit_put(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, tailcopy_kit_blob blob) {
    uint32_t idx = kit_find(disk, folder, path);
    if (blob.len > TAILCOPY_KIT_BYTES) return false;
    if (idx == TAILCOPY_KIT_FILES) {
        tailcopy_spot spot = {.path = path, .folder = folder};
        idx = kit_alloc(disk, false);
        if (idx == TAILCOPY_KIT_FILES) return false;
        kit_init_entry(disk, idx, &spot, false);
        disk->files[idx].existed_sync = true;
    }
    if (blob.len > 0u) memcpy(disk->data[disk->files[idx].data_slot], blob.bytes, blob.len);
    disk->files[idx].visible = blob.len;
    disk->files[idx].synced = blob.len;
    return true;
}

bool tailcopy_kit_put_pat(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, uint64_t size) {
    uint32_t idx = kit_find(disk, folder, path);
    if (idx == TAILCOPY_KIT_FILES) {
        tailcopy_spot spot = {.path = path, .folder = folder};
        idx = kit_alloc(disk, true);
        if (idx == TAILCOPY_KIT_FILES) return false;
        kit_init_entry(disk, idx, &spot, true);
        disk->files[idx].existed_sync = true;
    }
    disk->files[idx].visible = size;
    disk->files[idx].synced = size;
    return true;
}

bool tailcopy_kit_replace(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, tailcopy_kit_blob blob) {
    uint32_t idx = kit_find(disk, folder, path);
    if (idx != TAILCOPY_KIT_FILES) disk->files[idx].used = false;
    return tailcopy_kit_put(disk, folder, path, blob);
}

bool tailcopy_kit_cut_file(tailcopy_kit_disk *disk, int32_t folder, core_str_t path, uint64_t size) {
    uint32_t idx = kit_find(disk, folder, path);
    if (idx == TAILCOPY_KIT_FILES) return false;
    disk->files[idx].visible = size;
    disk->files[idx].synced = size;
    return true;
}

bool tailcopy_kit_erase(tailcopy_kit_disk *disk, int32_t folder, core_str_t path) {
    uint32_t idx = kit_find(disk, folder, path);
    if (idx == TAILCOPY_KIT_FILES) return false;
    disk->files[idx].used = false;
    return true;
}

bool tailcopy_kit_has(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path) {
    return kit_find(disk, folder, path) != TAILCOPY_KIT_FILES;
}

bool tailcopy_kit_equal(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path, tailcopy_kit_blob blob) {
    uint32_t idx = kit_find(disk, folder, path);
    if (idx == TAILCOPY_KIT_FILES || disk->files[idx].visible != blob.len) return false;
    return blob.len == 0u || memcmp(disk->data[disk->files[idx].data_slot], blob.bytes, blob.len) == 0;
}

bool tailcopy_kit_equal_pat(const tailcopy_kit_disk *disk, int32_t folder, core_str_t path, uint64_t size) {
    uint32_t idx = kit_find(disk, folder, path);
    if (idx == TAILCOPY_KIT_FILES || disk->files[idx].visible != size) return false;
    if (disk->files[idx].pattern) return true;
    for (uint64_t pos = 0; pos < size; pos++) {
        if (disk->data[disk->files[idx].data_slot][pos] != ((pos % KIT_PAT_MOD) & 0xffu)) return false;
    }
    return true;
}

void tailcopy_kit_revive(tailcopy_kit_disk *disk) {
    disk->dead = false;
    disk->die_at = 0;
    for (uint32_t idx = 0; idx < TAILCOPY_KIT_FILES; idx++) {
        tailcopy_kit_file *file = &disk->files[idx];
        if (!file->used) continue;
        if (!file->existed_sync) {
            file->used = false;
            continue;
        }
        file->visible = file->synced;
        file->removed_vis = file->removed_sync;
        if (file->removed_sync) file->used = false;
    }
}

uint32_t tailcopy_kit_count_told(const tailcopy_kit_world *world, uint32_t machine, tailcopy_says what) {
    uint32_t count = 0;
    for (uint32_t idx = 0; idx < world->told_count; idx++) {
        if (world->told[idx].machine == machine && world->told[idx].what == what) count++;
    }
    return count;
}

void tailcopy_kit_replay(tailcopy_kit_world *world) {
    core_str_t data = {(const char *)world->kept.bytes, world->kept.length};
    if (!world->has_kept) return;
    kit_push(world, world->kept.from, world->kept.into, data);
    tailcopy_kit_deliver(world);
}
