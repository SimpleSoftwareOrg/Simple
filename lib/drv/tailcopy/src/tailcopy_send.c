#include <string.h>

#include "lib/drv/tailcopy/src/tailcopy_internal.h"

static void tailcopy_start_own_hash(tailcopy *copy, uint32_t index) {
    tailcopy_file *file = &copy->files[index];
    copy->own_hash.runs = true;
    copy->own_hash.index = index;
    copy->own_hash.generation = file->generation;
    copy->own_hash.place = 0;
    copy->own_hash.until = file->check;
    tailcopy_hash_begin(&copy->own_hash);
}

static void tailcopy_pick_own_hash(tailcopy *copy) {
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        if (copy->files[idx].step == TAILCOPY_HASHES && !copy->files[idx].absent) {
            tailcopy_start_own_hash(copy, idx);
            return;
        }
    }
}

void tailcopy_send_hash(tailcopy *copy, uint64_t now_ms) {
    tailcopy_file *file;
    tailcopy_spot spot;
    int32_t status;
    (void)now_ms;
    if (!copy->own_hash.runs) tailcopy_pick_own_hash(copy);
    if (!copy->own_hash.runs) return;
    file = &copy->files[copy->own_hash.index];
    spot = tailcopy_original_spot(copy, file);
    status = tailcopy_hash_step(copy, &copy->own_hash, &spot, file->digest);
    if (status == 0) return;
    if (status == 1) {
        file->step = TAILCOPY_CHECKS;
        file->ask_ms = 0;
    } else {
        tailcopy_to_asks(copy, copy->own_hash.index);
    }
}

static bool tailcopy_file_ready(const tailcopy *copy, const tailcopy_file *file, uint64_t now_ms) {
    return copy->into != 0u && tailcopy_can_send(copy, copy->into) && !file->absent && now_ms >= file->wait_ms;
}

static void tailcopy_ask_one(tailcopy *copy, tailcopy_file *file, uint64_t now_ms) {
    listframe *frame = &copy->parsed;
    if (file->ask_ms != 0u && now_ms - file->ask_ms < TAILCOPY_ASK_MS) return;
    memset(frame, 0, sizeof *frame);
    frame->kind = LISTFRAME_TAIL;
    frame->name = tailcopy_file_name(file);
    frame->body.tail.generation = file->generation;
    frame->body.tail.last = 1u;
    if (file->step == TAILCOPY_CHECKS) {
        frame->body.tail.whole = file->check;
        frame->body.tail.begin = file->check;
        memcpy(frame->body.tail.digest, file->digest, sizeof frame->body.tail.digest);
    }
    if (tailcopy_out(copy, copy->into, frame)) file->ask_ms = now_ms;
}

void tailcopy_send_asks(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        tailcopy_file *file = &copy->files[idx];
        if ((file->step == TAILCOPY_ASKS || file->step == TAILCOPY_CHECKS) && tailcopy_file_ready(copy, file, now_ms)) {
            tailcopy_ask_one(copy, file, now_ms);
        }
    }
}

static bool tailcopy_out_piece(tailcopy *copy, tailcopy_file *file, uint32_t count) {
    listframe *frame = &copy->parsed;
    memset(frame, 0, sizeof *frame);
    frame->kind = LISTFRAME_TAIL;
    frame->name = tailcopy_file_name(file);
    frame->bytes = copy->work;
    frame->count = count;
    frame->body.tail.generation = file->generation;
    frame->body.tail.begin = file->sent;
    frame->body.tail.whole = file->mark.size;
    return tailcopy_out(copy, copy->into, frame);
}

static int32_t tailcopy_send_piece(tailcopy *copy, tailcopy_file *file, uint64_t now_ms) {
    uint64_t left = file->mark.size - file->sent;
    uint32_t want = left < LISTFRAME_TAIL_BYTES ? (left & UINT32_MAX) : LISTFRAME_TAIL_BYTES;
    tailcopy_spot spot = tailcopy_original_spot(copy, file);
    tailcopy_piece piece = {.place = file->sent, .bytes = copy->work, .count = want};
    int64_t got;
    if (copy->allowance < want) return -1;
    got = copy->config.sys->read(copy->config.sys_context, &spot, &piece);
    if (got <= 0 || got > want) return 0;
    if (!tailcopy_out_piece(copy, file, got & UINT32_MAX)) return -1;
    if (file->sent == file->safe) file->heard_ms = now_ms;
    file->sent += got & UINT32_MAX;
    copy->allowance -= got & UINT32_MAX;
    return 1;
}

static bool tailcopy_can_grow(const tailcopy *copy, tailcopy_file *file, uint64_t now_ms) {
    if (file->step != TAILCOPY_GROWS || !tailcopy_file_ready(copy, file, now_ms)) return false;
    if (file->sent > file->safe && now_ms - file->heard_ms >= TAILCOPY_QUIET_MS) file->sent = file->safe;
    return file->sent < file->mark.size && file->sent - file->safe < TAILCOPY_AHEAD;
}

static uint32_t tailcopy_bytes_round(tailcopy *copy, uint64_t now_ms, bool *stopped) {
    uint32_t sent = 0;
    for (uint32_t off = 0; off < TAILCOPY_FILES; off++) {
        uint32_t idx = (copy->next_file + off) % TAILCOPY_FILES;
        tailcopy_file *file = &copy->files[idx];
        int32_t res;
        if (!tailcopy_can_grow(copy, file, now_ms)) continue;
        res = tailcopy_send_piece(copy, file, now_ms);
        if (res < 0) {
            copy->next_file = idx;
            *stopped = true;
            return sent;
        }
        if (res > 0) sent++;
    }
    copy->next_file = (copy->next_file + sent) % TAILCOPY_FILES;
    return sent;
}

void tailcopy_send_bytes(tailcopy *copy, uint64_t now_ms) {
    bool stopped = false;
    if (copy->into == 0u || !tailcopy_can_send(copy, copy->into)) return;
    while (!stopped && copy->allowance > 0u) {
        if (tailcopy_bytes_round(copy, now_ms, &stopped) == 0u) break;
    }
}

static void tailcopy_bump_gen(tailcopy *copy, uint32_t index) {
    tailcopy_file *file = &copy->files[index];
    if (file->generation == tailcopy_gen_max) {
        tailcopy_file_evict(copy, index);
        return;
    }
    tailcopy_hash_drop_file(copy, index);
    file->generation++;
    file->sent = 0;
    file->safe = 0;
    file->step = TAILCOPY_GROWS;
    file->check = 0;
    tailcopy_tell(copy, TAILCOPY_SAYS_ANEW, tailcopy_file_name(file), copy->config.machine);
}

static void tailcopy_reset_grow(tailcopy_file *file, uint32_t generation) {
    file->generation = generation;
    file->sent = 0;
    file->safe = 0;
    file->step = TAILCOPY_GROWS;
}

static void tailcopy_at_asks(tailcopy *copy, uint32_t index, const listframe_tail_at *ans) {
    tailcopy_file *file = &copy->files[index];
    if (ans->answer != LISTFRAME_TAIL_BEHIND) return;
    if (ans->begin == 0u) {
        tailcopy_reset_grow(file, ans->generation);
    } else if (ans->begin > file->mark.size) {
        if (ans->generation == tailcopy_gen_max) tailcopy_file_evict(copy, index);
        else tailcopy_reset_grow(file, ans->generation + 1u);
    } else {
        file->generation = ans->generation;
        file->check = ans->begin;
        file->step = TAILCOPY_HASHES;
    }
}

static void tailcopy_check_passed(const tailcopy *copy, tailcopy_file *file) {
    file->sent = file->check;
    file->safe = file->check;
    if (file->closing && file->check == file->mark.size) {
        file->step = TAILCOPY_DONE;
        tailcopy_tell(copy, TAILCOPY_SAYS_CLOSED, tailcopy_file_name(file), copy->config.machine);
    } else {
        file->step = TAILCOPY_GROWS;
    }
}

static void tailcopy_at_checks(tailcopy *copy, uint32_t index, const listframe_tail_at *ans) {
    tailcopy_file *file = &copy->files[index];
    if (ans->answer == LISTFRAME_TAIL_BEHIND) {
        tailcopy_to_asks(copy, index);
    } else if (ans->answer == LISTFRAME_TAIL_DIFFERS && ans->generation == file->generation) {
        if (file->closing) tailcopy_tell(copy, TAILCOPY_SAYS_DIFFERS, tailcopy_file_name(file), copy->config.machine);
        tailcopy_bump_gen(copy, index);
    } else if (ans->answer == LISTFRAME_TAIL_FITS && ans->generation == file->generation && ans->begin == file->check) {
        tailcopy_check_passed(copy, file);
    }
}

static void tailcopy_at_grows_fits(tailcopy *copy, uint32_t index, const listframe_tail_at *ans) {
    tailcopy_file *file = &copy->files[index];
    if (ans->generation > file->generation) {
        tailcopy_to_asks(copy, index);
    } else if (ans->generation == file->generation && ans->begin <= file->mark.size) {
        if (ans->begin > file->safe) file->safe = ans->begin;
        if (ans->begin > file->sent) file->sent = ans->begin;
    }
}

static void tailcopy_at_grows(tailcopy *copy, uint32_t index, const listframe_tail_at *ans) {
    tailcopy_file *file = &copy->files[index];
    if (ans->answer == LISTFRAME_TAIL_FULL) {
        file->sent = file->safe;
    } else if (ans->answer == LISTFRAME_TAIL_FITS) {
        tailcopy_at_grows_fits(copy, index, ans);
    } else if (ans->answer == LISTFRAME_TAIL_BEHIND) {
        if (ans->generation > file->generation || (ans->generation == file->generation && ans->begin > file->mark.size)) {
            tailcopy_to_asks(copy, index);
        } else if (ans->generation == file->generation) {
            file->sent = ans->begin;
            file->safe = ans->begin;
        }
    }
}

void tailcopy_take_at(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms) {
    const listframe_tail_at *ans = &frame->body.tail_at;
    uint32_t idx = machine == copy->into ? tailcopy_file_find(copy, frame->name) : TAILCOPY_FILES;
    tailcopy_file *file;
    if (idx == TAILCOPY_FILES || copy->files[idx].step == TAILCOPY_DONE) return;
    file = &copy->files[idx];
    file->heard_ms = now_ms;
    if (ans->answer == LISTFRAME_TAIL_FULL || ans->answer == LISTFRAME_TAIL_DROPPED) file->wait_ms = now_ms + TAILCOPY_FULL_MS;
    if (ans->answer == LISTFRAME_TAIL_DROPPED) {
        tailcopy_to_asks(copy, idx);
        return;
    }
    if (file->step == TAILCOPY_ASKS) tailcopy_at_asks(copy, idx, ans);
    else if (file->step == TAILCOPY_CHECKS) tailcopy_at_checks(copy, idx, ans);
    else if (file->step == TAILCOPY_GROWS) tailcopy_at_grows(copy, idx, ans);
}
