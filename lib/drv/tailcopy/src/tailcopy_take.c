#include <errno.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/tailcopy/src/tailcopy_internal.h"

typedef struct tailcopy_rx {
    const listframe *frame;
    uint64_t now_ms;
    uint32_t machine;
    uint32_t idx;
} tailcopy_rx;

static uint64_t tailcopy_next_used(const tailcopy *copy) {
    uint64_t best = 0;
    for (uint32_t idx = 0; idx < TAILCOPY_COPIES; idx++) {
        if (copy->copies[idx].used > best) best = copy->copies[idx].used;
    }
    return best + 1u;
}

static uint32_t tailcopy_copy_slot(const tailcopy *copy) {
    uint32_t best = TAILCOPY_COPIES;
    for (uint32_t idx = 0; idx < TAILCOPY_COPIES; idx++) {
        const tailcopy_copy *row = &copy->copies[idx];
        if (row->length == 0u) return idx;
        if (row->synced != row->bytes || row->fresh) continue;
        if (best == TAILCOPY_COPIES || row->used < copy->copies[best].used) best = idx;
    }
    return best;
}

static bool tailcopy_see_gen(const tailcopy *copy, core_str_t name, uint32_t gen, uint64_t *size) {
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot = tailcopy_copy_spot(copy, room, name, gen);
    tailcopy_mark mark = {0};
    if (copy->config.sys->see(copy->config.sys_context, &spot, &mark) < 0) return false;
    *size = mark.size;
    return true;
}

__attribute__((noinline)) static void tailcopy_drop_older(tailcopy *copy, tailcopy_copy *row) {
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot = tailcopy_copy_spot(copy, room, tailcopy_copy_name(row), row->older);
    int64_t ans = copy->config.sys->remove(copy->config.sys_context, &spot);
    if (ans == 0 || ans == -ENOENT) {
        row->older = 0;
        row->older_bytes = 0;
    }
}

static bool tailcopy_settle(tailcopy *copy, tailcopy_copy *row) {
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    if (row->generation == 0u) return true;
    if (row->synced < row->bytes || row->fresh) {
        tailcopy_spot spot = tailcopy_copy_spot(copy, room, tailcopy_copy_name(row), row->generation);
        if (copy->config.sys->sync(copy->config.sys_context, &spot, row->fresh) < 0) return false;
        row->synced = row->bytes;
        row->fresh = false;
        row->dirty_ms = 0;
    }
    if (row->older > 0u && row->synced >= row->older_bytes) tailcopy_drop_older(copy, row);
    return true;
}

static bool tailcopy_sync_older(const tailcopy *copy, const tailcopy_copy *row) {
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot;
    if (row->older == 0u) return true;
    spot = tailcopy_copy_spot(copy, room, tailcopy_copy_name(row), row->older);
    return copy->config.sys->sync(copy->config.sys_context, &spot, true) >= 0;
}

static bool tailcopy_copy_load(tailcopy *copy, tailcopy_copy *row, core_str_t name) {
    tailcopy_spot spot = {.path = name, .folder = copy->config.copies};
    uint32_t found[2] = {0, 0};
    if (copy->config.sys->newest(copy->config.sys_context, &spot, found) < 0) return false;
    memset(row, 0, sizeof *row);
    memcpy(row->name, name.ptr, name.len);
    row->length = core_at_most_u32(name.len, TAILCOPY_NAME_MOST);
    row->used = tailcopy_next_used(copy);
    if (found[0] == 0u) return true;
    if (!tailcopy_see_gen(copy, name, found[0], &row->bytes)) return false;
    row->generation = found[0];
    row->fresh = true;
    if (found[1] != 0u && !tailcopy_see_gen(copy, name, found[1], &row->older_bytes)) return false;
    row->older = found[1];
    return tailcopy_settle(copy, row) && tailcopy_sync_older(copy, row);
}

static uint32_t tailcopy_copy_of(tailcopy *copy, core_str_t name) {
    uint32_t idx;
    for (idx = 0; idx < TAILCOPY_COPIES; idx++) {
        if (copy->copies[idx].length > 0u && core_str_eq(tailcopy_copy_name(&copy->copies[idx]), name)) {
            copy->copies[idx].used = tailcopy_next_used(copy);
            return idx;
        }
    }
    idx = tailcopy_copy_slot(copy);
    if (idx == TAILCOPY_COPIES) return TAILCOPY_COPIES;
    tailcopy_hash_drop_copy(copy, idx);
    if (tailcopy_copy_load(copy, &copy->copies[idx], name)) return idx;
    memset(&copy->copies[idx], 0, sizeof copy->copies[idx]);
    return TAILCOPY_COPIES;
}

void tailcopy_copy_evict_name(tailcopy *copy, core_str_t name) {
    for (uint32_t idx = 0; idx < TAILCOPY_COPIES; idx++) {
        if (copy->copies[idx].length > 0u && core_str_eq(tailcopy_copy_name(&copy->copies[idx]), name)) {
            tailcopy_hash_drop_copy(copy, idx);
            memset(&copy->copies[idx], 0, sizeof copy->copies[idx]);
        }
    }
}

static void tailcopy_answer_settled(tailcopy *copy, const tailcopy_rx *rx_ctx, listframe_tail_answer kind) {
    tailcopy_copy *row = &copy->copies[rx_ctx->idx];
    uint32_t gen = row->generation > 0u ? row->generation : rx_ctx->frame->body.tail.generation;
    listframe_tail_at ans = {.generation = gen, .begin = row->synced};
    if (!tailcopy_settle(copy, row)) {
        ans.answer = LISTFRAME_TAIL_FULL;
    } else {
        ans.answer = kind & UINT16_MAX;
        ans.begin = row->synced;
    }
    tailcopy_say_at(copy, rx_ctx->machine, tailcopy_copy_name(row), &ans);
}

static void tailcopy_new_gen(tailcopy *copy, uint32_t idx, uint32_t gen) {
    tailcopy_copy *row = &copy->copies[idx];
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_hash_drop_copy(copy, idx);
    if (row->older > 0u) {
        tailcopy_spot old_spot = tailcopy_copy_spot(copy, room, tailcopy_copy_name(row), row->generation);
        (void)copy->config.sys->remove(copy->config.sys_context, &old_spot);
    } else if (row->generation > 0u) {
        row->older = row->generation;
        row->older_bytes = row->synced;
    }
    row->generation = gen;
    row->bytes = 0;
    row->synced = 0;
    row->fresh = true;
    row->dirty_ms = 0;
    row->asked_ms = 0;
}

static void tailcopy_append_bytes(tailcopy *copy, const tailcopy_rx *rx_ctx) {
    tailcopy_copy *row = &copy->copies[rx_ctx->idx];
    const listframe *frame = rx_ctx->frame;
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot = tailcopy_copy_spot(copy, room, tailcopy_copy_name(row), row->generation);
    tailcopy_piece piece = {.place = frame->body.tail.begin, .bytes = copy->work, .count = frame->count};
    if (frame->count > TAILCOPY_WORK_BYTES) return;
    if (frame->count > 0u) memcpy(copy->work, frame->bytes, frame->count);
    if (copy->config.sys->append(copy->config.sys_context, &spot, &piece) < 0) {
        listframe_tail_at full = {.generation = row->generation, .begin = row->synced, .answer = LISTFRAME_TAIL_FULL};
        tailcopy_say_at(copy, rx_ctx->machine, frame->name, &full);
        tailcopy_hash_drop_copy(copy, rx_ctx->idx);
        memset(row, 0, sizeof *row);
        return;
    }
    if (row->bytes == row->synced) row->dirty_ms = rx_ctx->now_ms;
    row->bytes += frame->count;
    row->asked_ms = 0;
}

static void tailcopy_take_bytes(tailcopy *copy, const tailcopy_rx *rx_ctx) {
    tailcopy_copy *row = &copy->copies[rx_ctx->idx];
    const listframe_tail *tail = &rx_ctx->frame->body.tail;
    if (tail->generation < row->generation) {
        tailcopy_answer_settled(copy, rx_ctx, LISTFRAME_TAIL_BEHIND);
    } else if (tail->generation > row->generation && tail->begin > 0u) {
        listframe_tail_at ans = {.generation = tail->generation, .begin = 0, .answer = LISTFRAME_TAIL_BEHIND};
        tailcopy_say_at(copy, rx_ctx->machine, rx_ctx->frame->name, &ans);
    } else if (tail->generation > row->generation) {
        tailcopy_new_gen(copy, rx_ctx->idx, tail->generation);
        tailcopy_append_bytes(copy, rx_ctx);
    } else if (tail->begin > row->bytes) {
        tailcopy_answer_settled(copy, rx_ctx, LISTFRAME_TAIL_BEHIND);
    } else if (tail->begin < row->bytes) {
        if (row->asked_ms != 0u && rx_ctx->now_ms - row->asked_ms < TAILCOPY_ASKED_MS) return;
        tailcopy_answer_settled(copy, rx_ctx, LISTFRAME_TAIL_FITS);
    } else {
        tailcopy_append_bytes(copy, rx_ctx);
    }
}

static void tailcopy_start_copy_hash(tailcopy *copy, const tailcopy_rx *rx_ctx) {
    tailcopy_copy *row = &copy->copies[rx_ctx->idx];
    const listframe_tail *tail = &rx_ctx->frame->body.tail;
    if (!tailcopy_settle(copy, row)) {
        listframe_tail_at full = {.generation = row->generation, .begin = row->synced, .answer = LISTFRAME_TAIL_FULL};
        tailcopy_say_at(copy, rx_ctx->machine, tailcopy_copy_name(row), &full);
        return;
    }
    if (copy->copy_hash.runs) return;
    copy->copy_hash.runs = true;
    copy->copy_hash.index = rx_ctx->idx;
    copy->copy_hash.generation = row->generation;
    copy->copy_hash.machine = rx_ctx->machine;
    copy->copy_hash.place = 0;
    copy->copy_hash.until = tail->whole;
    memcpy(copy->copy_hash.wanted, tail->digest, sizeof copy->copy_hash.wanted);
    tailcopy_hash_begin(&copy->copy_hash);
}

static void tailcopy_take_check(tailcopy *copy, const tailcopy_rx *rx_ctx) {
    tailcopy_copy *row = &copy->copies[rx_ctx->idx];
    const listframe_tail *tail = &rx_ctx->frame->body.tail;
    row->asked_ms = rx_ctx->now_ms;
    if (tail->whole == 0u || tail->generation < row->generation || (tail->generation == row->generation && row->bytes < tail->whole)) {
        tailcopy_answer_settled(copy, rx_ctx, LISTFRAME_TAIL_BEHIND);
    } else if (tail->generation > row->generation) {
        listframe_tail_at ans = {.generation = tail->generation, .begin = 0, .answer = LISTFRAME_TAIL_BEHIND};
        tailcopy_say_at(copy, rx_ctx->machine, rx_ctx->frame->name, &ans);
    } else if (row->bytes > tail->whole) {
        tailcopy_answer_settled(copy, rx_ctx, LISTFRAME_TAIL_DIFFERS);
    } else {
        tailcopy_start_copy_hash(copy, rx_ctx);
    }
}

void tailcopy_take_tail(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms) {
    tailcopy_rx rx_ctx = {.frame = frame, .now_ms = now_ms, .machine = machine};
    if (!tailcopy_name_from(frame->name, machine) || frame->body.tail.generation == 0u) return;
    if (tailcopy_drop_find(copy, frame->name) != NULL) {
        listframe_tail_at ans = {.generation = frame->body.tail.generation, .answer = LISTFRAME_TAIL_DROPPED};
        tailcopy_say_at(copy, machine, frame->name, &ans);
        return;
    }
    rx_ctx.idx = tailcopy_copy_of(copy, frame->name);
    if (rx_ctx.idx == TAILCOPY_COPIES) {
        listframe_tail_at full = {.generation = frame->body.tail.generation, .answer = LISTFRAME_TAIL_FULL};
        tailcopy_say_at(copy, machine, frame->name, &full);
        return;
    }
    if (frame->body.tail.last == 1u) tailcopy_take_check(copy, &rx_ctx);
    else tailcopy_take_bytes(copy, &rx_ctx);
}

void tailcopy_take_hash(tailcopy *copy) {
    tailcopy_copy *row;
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot;
    unsigned char digest[LISTFRAME_DIGEST_BYTES];
    listframe_tail_at ans;
    if (!copy->copy_hash.runs) return;
    row = &copy->copies[copy->copy_hash.index];
    spot = tailcopy_copy_spot(copy, room, tailcopy_copy_name(row), copy->copy_hash.generation);
    if (tailcopy_hash_step(copy, &copy->copy_hash, &spot, digest) != 1) return;
    ans.generation = copy->copy_hash.generation;
    ans.begin = copy->copy_hash.until;
    ans.answer = memcmp(digest, copy->copy_hash.wanted, sizeof digest) == 0 ? LISTFRAME_TAIL_FITS : LISTFRAME_TAIL_DIFFERS;
    tailcopy_say_at(copy, copy->copy_hash.machine, tailcopy_copy_name(row), &ans);
}

void tailcopy_sync_all(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < TAILCOPY_COPIES; idx++) {
        tailcopy_copy *row = &copy->copies[idx];
        uint32_t owner;
        if (row->length == 0u || row->synced == row->bytes || now_ms - row->dirty_ms < TAILCOPY_SYNC_MS) continue;
        owner = tailcopy_name_machine(tailcopy_copy_name(row));
        if (!tailcopy_settle(copy, row)) continue;
        if (row->asked_ms == 0u || now_ms - row->asked_ms >= TAILCOPY_ASKED_MS) {
            listframe_tail_at ans = {.generation = row->generation, .begin = row->synced, .answer = LISTFRAME_TAIL_FITS};
            tailcopy_say_at(copy, owner, tailcopy_copy_name(row), &ans);
        }
    }
}

static uint64_t tailcopy_find_newline(tailcopy *copy, const tailcopy_spot *spot, uint64_t limit) {
    while (limit > 0u) {
        uint32_t want = limit < TAILCOPY_WORK_BYTES ? (limit & UINT32_MAX) : TAILCOPY_WORK_BYTES;
        uint64_t start = limit - want;
        tailcopy_piece piece = {.place = start, .bytes = copy->work, .count = want};
        int64_t got = copy->config.sys->read(copy->config.sys_context, spot, &piece);
        if (got <= 0) return 0;
        for (int64_t idx = got - 1; idx >= 0; idx--) {
            if (copy->work[idx] == '\n') return start + (uint64_t)idx + 1u;
        }
        limit = start;
    }
    return 0;
}

tailcopy_rc tailcopy_whole(tailcopy *copy, core_str_t name, tailcopy_reading *reading) {
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot;
    uint32_t idx;
    const tailcopy_copy *row;
    if (copy == NULL || reading == NULL || !tailcopy_name_valid(name)) return TAILCOPY_ARGUMENT;
    if (tailcopy_drop_find(copy, name) != NULL) return TAILCOPY_DROPPED;
    idx = tailcopy_copy_of(copy, name);
    if (idx == TAILCOPY_COPIES || copy->copies[idx].generation == 0u) return TAILCOPY_NO_SUCH;
    row = &copy->copies[idx];
    reading->generation = row->older > 0u ? row->older : row->generation;
    reading->bytes = row->older > 0u ? row->older_bytes : row->synced;
    spot = tailcopy_copy_spot(copy, room, name, reading->generation);
    reading->whole = tailcopy_find_newline(copy, &spot, reading->bytes);
    return TAILCOPY_OK;
}
