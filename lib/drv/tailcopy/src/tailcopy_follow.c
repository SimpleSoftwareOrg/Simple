#include <string.h>

#include "lib/drv/tailcopy/src/tailcopy_internal.h"

uint32_t tailcopy_file_find(const tailcopy *copy, core_str_t name) {
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        if (copy->files[idx].step != TAILCOPY_NO_FILE && core_str_eq(tailcopy_file_name(&copy->files[idx]), name)) {
            return idx;
        }
    }
    return TAILCOPY_FILES;
}

static uint32_t tailcopy_file_slot(const tailcopy *copy) {
    uint32_t best = TAILCOPY_FILES;
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        if (copy->files[idx].step == TAILCOPY_NO_FILE) return idx;
        if (copy->files[idx].step != TAILCOPY_DONE) continue;
        if (best == TAILCOPY_FILES || copy->files[idx].look_ms < copy->files[best].look_ms) {
            best = idx;
        }
    }
    return best;
}

void tailcopy_file_evict(tailcopy *copy, uint32_t index) {
    tailcopy_hash_drop_file(copy, index);
    memset(&copy->files[index], 0, sizeof copy->files[index]);
}

void tailcopy_to_asks(tailcopy *copy, uint32_t index) {
    tailcopy_file *file = &copy->files[index];
    tailcopy_hash_drop_file(copy, index);
    file->step = TAILCOPY_ASKS;
    file->ask_ms = 0;
    file->check = 0;
}

void tailcopy_all_to_asks(tailcopy *copy, bool reset_gen) {
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        tailcopy_file *file = &copy->files[idx];
        if (file->step == TAILCOPY_NO_FILE || file->step == TAILCOPY_DONE) continue;
        tailcopy_to_asks(copy, idx);
        if (reset_gen) {
            file->generation = 1u;
            file->sent = 0;
            file->safe = 0;
        }
    }
}

static void tailcopy_reopen_file(tailcopy *copy, uint32_t index) {
    tailcopy_file *file = &copy->files[index];
    tailcopy_to_asks(copy, index);
    file->closing = false;
    file->generation = 1u;
    file->sent = 0;
    file->safe = 0;
    file->wait_ms = 0;
    file->heard_ms = 0;
    file->look_ms = 0;
    file->behind_place = 0;
    file->behind_ms = 0;
    file->late = false;
    memset(file->digest, 0, sizeof file->digest);
}

static void tailcopy_init_slot(tailcopy_file *file, uint32_t set, core_str_t full, core_str_t path) {
    memset(file, 0, sizeof *file);
    memcpy(file->name, full.ptr, full.len);
    file->length = full.len & UINT32_MAX;
    file->path_at = (full.len - path.len) & UINT32_MAX;
    file->set = set;
    file->generation = 1u;
    file->step = TAILCOPY_ASKS;
}

tailcopy_rc tailcopy_follow(tailcopy *copy, uint32_t set, core_str_t path) {
    char room[TAILCOPY_NAME_MOST];
    core_str_t full = tailcopy_name(copy, room, set, path);
    uint32_t idx;
    if (full.len == 0u) return TAILCOPY_ARGUMENT;
    if (tailcopy_drop_find(copy, full) != NULL) return TAILCOPY_DROPPED;
    idx = tailcopy_file_find(copy, full);
    if (idx < TAILCOPY_FILES) {
        if (copy->files[idx].step == TAILCOPY_DONE) tailcopy_reopen_file(copy, idx);
        return TAILCOPY_OK;
    }
    idx = tailcopy_file_slot(copy);
    if (idx == TAILCOPY_FILES) return TAILCOPY_FULL;
    tailcopy_init_slot(&copy->files[idx], set, full, path);
    return TAILCOPY_OK;
}

tailcopy_rc tailcopy_close(tailcopy *copy, core_str_t name) {
    uint32_t idx = copy == NULL ? TAILCOPY_FILES : tailcopy_file_find(copy, name);
    if (idx == TAILCOPY_FILES) return TAILCOPY_NO_SUCH;
    copy->files[idx].closing = true;
    copy->files[idx].look_ms = 0;
    return TAILCOPY_OK;
}

tailcopy_rc tailcopy_leave(tailcopy *copy, core_str_t name) {
    uint32_t idx = copy == NULL ? TAILCOPY_FILES : tailcopy_file_find(copy, name);
    if (idx == TAILCOPY_FILES) return TAILCOPY_NO_SUCH;
    tailcopy_file_evict(copy, idx);
    return TAILCOPY_OK;
}

tailcopy_rc tailcopy_state_of(const tailcopy *copy, core_str_t name, tailcopy_state *state) {
    uint32_t idx = copy == NULL || state == NULL ? TAILCOPY_FILES : tailcopy_file_find(copy, name);
    const tailcopy_file *file;
    if (idx == TAILCOPY_FILES) return TAILCOPY_NO_SUCH;
    file = &copy->files[idx];
    *state = (tailcopy_state){
        .size = file->mark.size,
        .safe = file->safe,
        .generation = file->generation,
        .step = file->step,
        .late = file->late,
        .absent = file->absent,
    };
    if (file->step == TAILCOPY_DONE) {
        memcpy(state->digest, file->digest, sizeof state->digest);
    }
    return TAILCOPY_OK;
}

uint64_t tailcopy_behind(const tailcopy *copy, uint32_t set) {
    uint64_t total = 0;
    if (copy == NULL || set >= copy->config.set_count) return 0;
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        const tailcopy_file *file = &copy->files[idx];
        if (file->step != TAILCOPY_NO_FILE && file->set == set && file->mark.size > file->safe) {
            total += file->mark.size - file->safe;
        }
    }
    return total;
}

static void tailcopy_replace_file(tailcopy *copy, uint32_t idx, const tailcopy_mark *mark) {
    tailcopy_file *file = &copy->files[idx];
    file->absent = false;
    file->mark = *mark;
    file->sent = 0;
    file->safe = 0;
    tailcopy_hash_drop_file(copy, idx);
    if (file->step == TAILCOPY_ASKS) return;
    if (file->generation == tailcopy_gen_max) {
        tailcopy_file_evict(copy, idx);
        return;
    }
    file->generation++;
    file->step = TAILCOPY_GROWS;
    file->check = 0;
    tailcopy_tell(copy, TAILCOPY_SAYS_ANEW, tailcopy_file_name(file), copy->config.machine);
}

static void tailcopy_check_close(tailcopy *copy, tailcopy_file *file) {
    if (!file->closing || file->step != TAILCOPY_GROWS || file->safe != file->mark.size) return;
    if (file->mark.size == 0u) {
        file->step = TAILCOPY_DONE;
        tailcopy_hash_empty(file->digest);
        tailcopy_tell(copy, TAILCOPY_SAYS_CLOSED, tailcopy_file_name(file), copy->config.machine);
        return;
    }
    file->check = file->mark.size;
    file->step = TAILCOPY_HASHES;
}

static void tailcopy_look_one(tailcopy *copy, uint32_t idx, uint64_t now_ms) {
    tailcopy_file *file = &copy->files[idx];
    tailcopy_spot spot = tailcopy_original_spot(copy, file);
    tailcopy_mark mark = {0};
    bool diff;
    if (file->look_ms != 0u && now_ms - file->look_ms < TAILCOPY_LOOK_MS) return;
    file->look_ms = now_ms;
    if (copy->config.sys->see(copy->config.sys_context, &spot, &mark) < 0 || !mark.plain) {
        file->absent = true;
        return;
    }
    diff = file->mark.plain && (mark.number != file->mark.number || mark.device != file->mark.device || mark.size < file->sent);
    if (file->absent || diff) {
        tailcopy_replace_file(copy, idx, &mark);
    } else {
        file->mark = mark;
    }
    tailcopy_check_close(copy, file);
}

void tailcopy_look_all(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        if (copy->files[idx].step != TAILCOPY_NO_FILE && copy->files[idx].step != TAILCOPY_DONE) {
            tailcopy_look_one(copy, idx, now_ms);
        }
    }
}

static void tailcopy_check_late_one(const tailcopy *copy, tailcopy_file *file, uint64_t now_ms) {
    if (file->behind_place > file->mark.size) file->behind_place = file->mark.size;
    if (file->safe >= file->behind_place) {
        if (file->late) {
            file->late = false;
            tailcopy_tell(copy, TAILCOPY_SAYS_IN_TIME, tailcopy_file_name(file), copy->config.machine);
        }
        file->behind_place = 0;
    }
    if (file->behind_place == 0u && file->mark.size > file->safe) {
        file->behind_place = file->mark.size;
        file->behind_ms = now_ms;
    }
    if (file->behind_place > 0u && !file->late && now_ms - file->behind_ms > TAILCOPY_LATE_MS) {
        file->late = true;
        tailcopy_tell(copy, TAILCOPY_SAYS_LATE, tailcopy_file_name(file), copy->config.machine);
    }
}

void tailcopy_check_late_all(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < TAILCOPY_FILES; idx++) {
        if (copy->files[idx].step != TAILCOPY_NO_FILE) tailcopy_check_late_one(copy, &copy->files[idx], now_ms);
    }
}
