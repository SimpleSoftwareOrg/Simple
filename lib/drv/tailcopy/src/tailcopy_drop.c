#include <errno.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/tailcopy/src/tailcopy_internal.h"

uint32_t tailcopy_drop_find_index(const tailcopy *copy, core_str_t name) {
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) {
        if (copy->drops[idx].state != TAILCOPY_NO_DROP && core_str_eq(tailcopy_drop_name(&copy->drops[idx]), name)) return idx;
    }
    return TAILCOPY_DROPS;
}

const tailcopy_drop_row *tailcopy_drop_find(const tailcopy *copy, core_str_t name) {
    uint32_t idx = tailcopy_drop_find_index(copy, name);
    return idx < TAILCOPY_DROPS ? &copy->drops[idx] : NULL;
}

static uint32_t tailcopy_drop_waits(const tailcopy *copy, const tailcopy_drop_row *row) { return row->waits & copy->config.machines; }

static uint32_t tailcopy_drop_free_slot(const tailcopy *copy) {
    for (uint32_t idx = 0; idx < TAILCOPY_DROPS; idx++) {
        if (copy->drops[idx].state == TAILCOPY_NO_DROP) return idx;
    }
    return TAILCOPY_DROPS;
}

static void tailcopy_drop_evict_name(tailcopy *copy, core_str_t name) {
    uint32_t fidx = tailcopy_file_find(copy, name);
    if (fidx < TAILCOPY_FILES) tailcopy_file_evict(copy, fidx);
    tailcopy_copy_evict_name(copy, name);
}

static void tailcopy_drop_trim_end(tailcopy *copy) {
    while (copy->drop_end > 0u && copy->drops[copy->drop_end - 1u].state == TAILCOPY_NO_DROP) copy->drop_end--;
}

static bool tailcopy_drop_store(tailcopy *copy, uint32_t idx, tailcopy_drop_row *row, uint64_t now_ms) {
    if (tailcopy_book_append(copy, row) != TAILCOPY_OK) return false;
    copy->drops[idx] = *row;
    if (idx + 1u > copy->drop_end) copy->drop_end = idx + 1u;
    copy->times[idx] = (tailcopy_drop_time){.since_ms = now_ms, .all_ms = now_ms, .from = copy->config.machine};
    tailcopy_drop_evict_name(copy, tailcopy_drop_name(row));
    return true;
}

tailcopy_rc tailcopy_drop(tailcopy *copy, core_str_t name, uint64_t now_ms) {
    core_str_t set_name;
    core_str_t path;
    uint32_t idx;
    tailcopy_drop_row row = {0};
    if (copy == NULL || !tailcopy_name_split(name, &set_name, &path) || tailcopy_set_find(copy, set_name) == TAILCOPY_SETS) return TAILCOPY_ARGUMENT;
    idx = tailcopy_drop_find_index(copy, name);
    if (idx < TAILCOPY_DROPS && copy->drops[idx].owner == 1u) return copy->drops[idx].state == TAILCOPY_DROP_ENDED ? TAILCOPY_DROPPED : TAILCOPY_OK;
    if (idx == TAILCOPY_DROPS) idx = tailcopy_drop_free_slot(copy);
    if (idx == TAILCOPY_DROPS) return TAILCOPY_FULL;
    row = (tailcopy_drop_row){
        .waits = copy->config.machines & ~tailcopy_bit(copy->config.machine),
        .state = TAILCOPY_DROP_OPEN,
        .owner = 1u,
        .length = core_at_most_u8(name.len, TAILCOPY_NAME_MOST),
    };
    memcpy(row.name, name.ptr, name.len);
    return tailcopy_drop_store(copy, idx, &row, now_ms) ? TAILCOPY_OK : TAILCOPY_DISK;
}

static bool tailcopy_drop_rm_orig(const tailcopy *copy, core_str_t name) {
    core_str_t set_name;
    core_str_t path;
    uint32_t set_idx;
    tailcopy_spot spot;
    int64_t ans;
    if (tailcopy_name_machine(name) != copy->config.machine || !tailcopy_name_split(name, &set_name, &path)) return true;
    set_idx = tailcopy_set_find(copy, set_name);
    if (set_idx == TAILCOPY_SETS) return true;
    spot = (tailcopy_spot){.path = path, .folder = copy->sets[set_idx].folder};
    ans = copy->config.sys->remove(copy->config.sys_context, &spot);
    return ans == 0 || ans == -ENOENT || ans == -ELOOP || ans == -ENOTDIR;
}

__attribute__((noinline)) static int tailcopy_drop_rm_copies(const tailcopy *copy, core_str_t name, uint32_t *left) {
    char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1];
    tailcopy_spot spot = {.path = name, .folder = copy->config.copies};
    while (*left > 0u) {
        uint32_t found[2] = {0, 0};
        int64_t ans;
        if (copy->config.sys->newest(copy->config.sys_context, &spot, found) < 0) return -1;
        if (found[0] == 0u) return 1;
        spot = tailcopy_copy_spot(copy, room, name, found[0]);
        ans = copy->config.sys->remove(copy->config.sys_context, &spot);
        (*left)--;
        if (ans != 0 && ans != -ENOENT) return -1;
        spot = (tailcopy_spot){.path = name, .folder = copy->config.copies};
    }
    return 0;
}

__attribute__((noinline)) static void tailcopy_drop_mark_here(tailcopy *copy, uint32_t idx, uint64_t now_ms) {
    tailcopy_drop_row *row = &copy->drops[idx];
    tailcopy_drop_row next = *row;
    next.here = 1u;
    if (tailcopy_book_append(copy, &next) != TAILCOPY_OK) {
        copy->times[idx].retry_ms = now_ms + TAILCOPY_DROP_AGAIN_MS;
        return;
    }
    row->here = 1u;
    copy->times[idx].retry_ms = 0;
    if (row->owner == 0u && copy->times[idx].from != 0u) {
        tailcopy_say_drop(copy, copy->times[idx].from, tailcopy_drop_name(row), LISTFRAME_GONE_HERE);
    }
}

__attribute__((noinline)) static void tailcopy_drop_local(tailcopy *copy, uint64_t now_ms) {
    uint32_t left = TAILCOPY_REMOVE_TURN;
    for (uint32_t idx = 0; idx < copy->drop_end && left > 0u; idx++) {
        tailcopy_drop_row *row = &copy->drops[idx];
        int done;
        if (row->state == TAILCOPY_NO_DROP || row->here == 1u || now_ms < copy->times[idx].retry_ms) continue;
        if (!tailcopy_drop_rm_orig(copy, tailcopy_drop_name(row))) {
            copy->times[idx].retry_ms = now_ms + TAILCOPY_DROP_AGAIN_MS;
            continue;
        }
        done = tailcopy_drop_rm_copies(copy, tailcopy_drop_name(row), &left);
        if (done < 0) copy->times[idx].retry_ms = now_ms + TAILCOPY_DROP_AGAIN_MS;
        else if (done == 1) tailcopy_drop_mark_here(copy, idx, now_ms);
    }
}

__attribute__((noinline)) static void tailcopy_drop_finish(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) {
        tailcopy_drop_row *row = &copy->drops[idx];
        tailcopy_drop_row next;
        if (row->state != TAILCOPY_DROP_OPEN || row->owner != 1u || row->here != 1u || tailcopy_drop_waits(copy, row) != 0u) continue;
        if (now_ms < copy->times[idx].retry_ms) continue;
        next = *row;
        next.state = TAILCOPY_DROP_ENDED;
        next.waits = 0;
        if (tailcopy_book_append(copy, &next) != TAILCOPY_OK) {
            copy->times[idx].retry_ms = now_ms + TAILCOPY_DROP_AGAIN_MS;
            continue;
        }
        *row = next;
        copy->times[idx].since_ms = now_ms;
        copy->times[idx].retry_ms = 0;
        tailcopy_tell(copy, TAILCOPY_SAYS_DROPPED, tailcopy_drop_name(row), copy->config.machine);
    }
}

static bool tailcopy_send_drop_it(tailcopy *copy, uint32_t mach, core_str_t name) {
    memset(&copy->parsed, 0, sizeof copy->parsed);
    copy->parsed.kind = LISTFRAME_TAIL_DROP;
    copy->parsed.name = name;
    copy->parsed.body.tail_drop.generation = 1u;
    copy->parsed.body.tail_drop.step = LISTFRAME_DROP_IT;
    return tailcopy_out(copy, mach, &copy->parsed);
}

static void tailcopy_drop_warn(tailcopy *copy, uint32_t idx, uint64_t now_ms) {
    const tailcopy_drop_row *row = &copy->drops[idx];
    if (now_ms - copy->times[idx].since_ms < TAILCOPY_FULL_MS) return;
    for (uint32_t mach = 1u; mach <= LISTFRAME_MACHINES; mach++) {
        uint32_t bit = tailcopy_bit(mach);
        if ((tailcopy_drop_waits(copy, row) & bit) == 0u || (copy->times[idx].told & bit) != 0u) continue;
        copy->times[idx].told |= bit;
        tailcopy_tell(copy, TAILCOPY_SAYS_DROP_WAITS, tailcopy_drop_name(row), mach);
    }
}

static bool tailcopy_drop_say_peers(tailcopy *copy, core_str_t name, uint32_t targets, bool *any) {
    bool all_ok = true;
    for (uint32_t mach = 1u; mach <= LISTFRAME_MACHINES; mach++) {
        if ((targets & tailcopy_bit(mach)) == 0u || !tailcopy_can_send(copy, mach)) continue;
        if (tailcopy_send_drop_it(copy, mach, name)) *any = true;
        else all_ok = false;
    }
    return all_ok;
}

static void tailcopy_drop_say_one(tailcopy *copy, uint32_t idx, uint64_t now_ms) {
    const tailcopy_drop_row *row = &copy->drops[idx];
    bool refresh = now_ms - copy->times[idx].all_ms >= TAILCOPY_DROP_ALL_MS;
    bool any = false;
    tailcopy_drop_warn(copy, idx, now_ms);
    if (!refresh && copy->times[idx].said_ms != 0u && now_ms - copy->times[idx].said_ms < TAILCOPY_DROP_AGAIN_MS) return;
    if (!tailcopy_drop_say_peers(copy, tailcopy_drop_name(row), refresh ? copy->config.machines : tailcopy_drop_waits(copy, row), &any) || !any) return;
    copy->times[idx].said_ms = now_ms;
    copy->times[idx].said = true;
    if (refresh) copy->times[idx].all_ms = now_ms;
}

__attribute__((noinline)) static void tailcopy_drop_say(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) {
        if (copy->drops[idx].state == TAILCOPY_DROP_OPEN && copy->drops[idx].owner == 1u) tailcopy_drop_say_one(copy, idx, now_ms);
    }
}

static uint32_t tailcopy_greet_mach(tailcopy *copy, uint32_t mach, uint32_t idx, uint64_t now_ms) {
    while (idx < copy->drop_end) {
        const tailcopy_drop_row *row = &copy->drops[idx];
        if (row->state == TAILCOPY_DROP_OPEN && row->owner == 1u) {
            if (!tailcopy_send_drop_it(copy, mach, tailcopy_drop_name(row))) return idx;
            copy->times[idx].said_ms = now_ms;
            copy->times[idx].said = true;
        }
        idx++;
    }
    return TAILCOPY_DROPS;
}

__attribute__((noinline)) static void tailcopy_drop_greet(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t mach = 1u; mach <= LISTFRAME_MACHINES; mach++) {
        uint32_t idx = copy->greeted[mach];
        if (mach == copy->config.machine || (copy->connected & tailcopy_bit(mach)) == 0u || idx == TAILCOPY_DROPS) continue;
        copy->greeted[mach] = tailcopy_greet_mach(copy, mach, idx, now_ms);
    }
}

__attribute__((noinline)) static void tailcopy_drop_expire(tailcopy *copy, uint64_t now_ms) {
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) {
        tailcopy_drop_row *row = &copy->drops[idx];
        tailcopy_drop_row next;
        if (row->state != TAILCOPY_DROP_ENDED || row->here != 1u || now_ms - copy->times[idx].since_ms < TAILCOPY_KEEP_MS) continue;
        if (now_ms < copy->times[idx].retry_ms) continue;
        next = *row;
        next.state = TAILCOPY_NO_DROP;
        if (tailcopy_book_append(copy, &next) != TAILCOPY_OK) {
            copy->times[idx].retry_ms = now_ms + TAILCOPY_DROP_AGAIN_MS;
            continue;
        }
        memset(row, 0, sizeof *row);
    }
    tailcopy_drop_trim_end(copy);
}

void tailcopy_drop_turn(tailcopy *copy, uint64_t now_ms) {
    tailcopy_drop_local(copy, now_ms);
    tailcopy_drop_finish(copy, now_ms);
    tailcopy_drop_say(copy, now_ms);
    tailcopy_drop_greet(copy, now_ms);
    tailcopy_drop_expire(copy, now_ms);
}

static void tailcopy_take_drop_it(tailcopy *copy, uint32_t machine, core_str_t name, uint64_t now_ms) {
    uint32_t idx = tailcopy_drop_find_index(copy, name);
    tailcopy_drop_row row = {0};
    if (idx < TAILCOPY_DROPS) {
        if (copy->drops[idx].state == TAILCOPY_DROP_ENDED) copy->times[idx].since_ms = now_ms;
        if (copy->drops[idx].here == 1u) tailcopy_say_drop(copy, machine, name, LISTFRAME_GONE_HERE);
        return;
    }
    idx = tailcopy_drop_free_slot(copy);
    if (idx == TAILCOPY_DROPS) return;
    row = (tailcopy_drop_row){.state = TAILCOPY_DROP_ENDED, .length = core_at_most_u8(name.len, TAILCOPY_NAME_MOST)};
    memcpy(row.name, name.ptr, name.len);
    if (tailcopy_drop_store(copy, idx, &row, now_ms)) copy->times[idx].from = machine;
}

static void tailcopy_take_gone(tailcopy *copy, uint32_t machine, core_str_t name) {
    uint32_t idx = tailcopy_drop_find_index(copy, name);
    uint32_t bit = tailcopy_bit(machine);
    tailcopy_drop_row next;
    if (idx == TAILCOPY_DROPS || copy->drops[idx].state != TAILCOPY_DROP_OPEN || copy->drops[idx].owner != 1u) return;
    if ((copy->drops[idx].waits & bit) == 0u) return;
    next = copy->drops[idx];
    next.waits &= ~bit;
    if (tailcopy_book_append(copy, &next) == TAILCOPY_OK) copy->drops[idx].waits = next.waits;
}

void tailcopy_take_drop(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms) {
    if (!tailcopy_name_valid(frame->name)) return;
    if (frame->body.tail_drop.step == LISTFRAME_DROP_IT) tailcopy_take_drop_it(copy, machine, frame->name, now_ms);
    else if (frame->body.tail_drop.step == LISTFRAME_GONE_HERE) tailcopy_take_gone(copy, machine, frame->name);
}

static bool tailcopy_drop_matches(const tailcopy *copy, const tailcopy_drop_row *row, uint32_t set, const tailcopy_pair *pair) {
    core_str_t set_name;
    core_str_t path;
    if (row->state == TAILCOPY_NO_DROP || !tailcopy_name_split(tailcopy_drop_name(row), &set_name, &path)) return false;
    if (!core_str_eq(set_name, copy->sets[set].name) || tailcopy_name_machine(tailcopy_drop_name(row)) != pair->from) return false;
    return pair->into == copy->config.machine ? row->here == 0u : (tailcopy_drop_waits(copy, row) & tailcopy_bit(pair->into)) != 0u;
}

uint32_t tailcopy_open_drops(const tailcopy *copy, uint32_t set, const tailcopy_pair *pair) {
    uint32_t count = 0;
    if (copy == NULL || pair == NULL || set >= copy->config.set_count) return 0;
    if (pair->from == 0u || pair->from > LISTFRAME_MACHINES || pair->into == 0u || pair->into > LISTFRAME_MACHINES) return 0;
    for (uint32_t idx = 0; idx < copy->drop_end; idx++) {
        if (tailcopy_drop_matches(copy, &copy->drops[idx], set, pair)) count++;
    }
    return count;
}
