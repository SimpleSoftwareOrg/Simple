#include "tools/hwmeter/hwothers.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "tools/hwmeter/hwparts.h"
#include "tools/hwmeter/hwprint.h"

enum { HWOTHERS_ARGUMENTS = 4, HWOTHERS_SECOND_MS = 1000, HWOTHERS_KIB = 1024 };

static const char *const hwothers_reasons[] = {
    [HWLEVEL_BAD_PATH] = "hwmeter: a group is a path below /sys/fs/cgroup, such as / or /work/box\n",
    [HWLEVEL_TOO_MANY] = "hwmeter: at most four groups\n",
    [HWLEVEL_INSIDE] = "hwmeter: one group lies inside another\n",
    [HWLEVEL_TOO_DEEP] = "hwmeter: the common parent of the groups lies too deep\n",
    [HWLEVEL_NO_OWN] = "hwmeter: the own group of this program is not below /sys/fs/cgroup\n",
};

static bool hwothers_prefix_match(core_str_t path, core_str_t prefix) {
    if (prefix.len == 1u) {
        return path.len > 0u && path.ptr[0] == '/';
    }
    return path.len >= prefix.len && memcmp(path.ptr, prefix.ptr, prefix.len) == 0
        && (path.len == prefix.len || path.ptr[prefix.len] == '/');
}

static bool hwothers_is_inside_given(const hwlevel_set *set, core_str_t path) {
    for (uint32_t pos = 0; pos < set->givens; pos++) {
        if (hwothers_prefix_match(path, set->given[pos])) {
            return true;
        }
    }
    return false;
}

static bool hwothers_is_ancestor_of_given(const hwlevel_set *set, core_str_t path) {
    for (uint32_t pos = 0; pos < set->givens; pos++) {
        core_str_t given = set->given[pos];
        if (given.len > path.len && hwothers_prefix_match(given, path)) {
            return true;
        }
    }
    return false;
}

static bool hwothers_seen_prefix(const hwlevel_set *set, uint32_t given_pos, core_str_t prefix) {
    for (uint32_t earlier = 0; earlier < given_pos; earlier++) {
        if (hwothers_prefix_match(set->given[earlier], prefix)) {
            return true;
        }
    }
    return false;
}

static bool hwothers_name_valid(const char *name, size_t length) {
    if (length == 0u || strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        return false;
    }
    return memchr(name, '/', length) == NULL && memchr(name, '\n', length) == NULL && memchr(name, '\t', length) == NULL;
}

static bool hwothers_join(const hwothers *others, core_str_t name, hwothers_group *slot) {
    size_t base = others->parent_len > 1u ? others->parent_len : 0u;
    if (base + 1u + name.len >= HWOTHERS_PATH_MAX) {
        return false;
    }
    if (base > 0u) {
        memcpy(slot->path, others->parent_path, base);
    }
    slot->path[base] = '/';
    memcpy(slot->path + base + 1u, name.ptr, name.len);
    slot->path[base + 1u + name.len] = '\0';
    slot->path_len = (uint16_t)(base + 1u + name.len);
    return true;
}

static bool hwothers_skip_root(const hwothers *others, const hwothers_group *slot) {
    core_str_t candidate = {slot->path, slot->path_len};
    if (!others->phase_roots) {
        return false;
    }
    return hwothers_is_inside_given(&others->loop->set, candidate) || hwothers_is_ancestor_of_given(&others->loop->set, candidate);
}

static bool hwothers_store_dir(hwothers *others, const hwothers_group *candidate) {
    hwothers_group *slot;
    if (others->active->count == HWOTHERS_GROUPS_MAX) {
        others->active->truncated = true;
        return false;
    }
    slot = &others->active->group[others->active->count++];
    *slot = *candidate;
    slot->parent = others->parent_index;
    slot->cpu_us = HWLINE_UNKNOWN;
    slot->mem_kib = HWLINE_UNKNOWN;
    return true;
}

static bool hwothers_take_dir(void *ctx, const char *name) {
    hwothers *others = ctx;
    core_str_t entry = core_str_from_cstr(name);
    if (!hwothers_name_valid(name, entry.len)) {
        return true;
    }
    if (!hwothers_join(others, entry, &others->scratch)) {
        others->active->too_long = true;
        return true;
    }
    if (hwothers_skip_root(others, &others->scratch)) {
        return true;
    }
    return hwothers_store_dir(others, &others->scratch);
}

static bool hwothers_build_sys_path(hwothers *others, core_str_t group) {
    core_buf_t into;
    (void)core_buf_init(&into, others->sys_path, sizeof others->sys_path);
    core_buf_put_str(&into, core_str_from_cstr("/sys/fs/cgroup"));
    core_buf_put(&into, group.ptr, group.len > 1u ? group.len : 0u);
    return !core_buf_overflow(&into);
}

static void hwothers_scan_dir(hwothers *others, core_str_t group, int32_t parent_index, bool phase_roots) {
    if (!hwothers_build_sys_path(others, group)) {
        others->active->too_long = true;
        return;
    }
    others->parent_path = group.ptr;
    others->parent_len = group.len;
    others->parent_index = parent_index;
    others->phase_roots = phase_roots;
    (void)others->list_dirs(others->dir_ctx, others->sys_path, hwothers_take_dir, others);
}

static void hwothers_scan_given_ancestors(hwothers *others, uint32_t given_pos) {
    core_str_t given = others->loop->set.given[given_pos];
    for (size_t length = 1; length < given.len && !others->active->truncated; length++) {
        core_str_t prefix = {given.ptr, length};
        if ((length > 1u && given.ptr[length] != '/') || hwothers_seen_prefix(&others->loop->set, given_pos, prefix)) {
            continue;
        }
        hwothers_scan_dir(others, prefix, -1, true);
    }
}

static int64_t hwothers_read_cpu(hwread *reader, core_str_t group) {
    core_str_t text;
    uint64_t value = 0;
    if (!hwread_file(reader, group, "cpu.stat", &text) || !kernkeys_find(text, core_str_from_cstr("usage_usec"), &value)) {
        return HWLINE_UNKNOWN;
    }
    return value <= INT64_MAX ? (int64_t)value : HWLINE_UNKNOWN;
}

static int64_t hwothers_add_cache(core_str_t text, const char *key, int64_t sum) {
    uint64_t value = 0;
    uint64_t kib;
    if (sum < 0 || !kernkeys_find(text, core_str_from_cstr(key), &value)) {
        return HWLINE_UNKNOWN;
    }
    kib = value / HWOTHERS_KIB;
    return kib <= (uint64_t)(INT64_MAX - sum) ? sum + (int64_t)kib : HWLINE_UNKNOWN;
}

static int64_t hwothers_read_mem(hwread *reader, core_str_t group) {
    core_str_t text;
    kernlimit limit;
    int64_t current;
    int64_t cache = 0;
    if (!hwread_file(reader, group, "memory.current", &text) || !kernkeys_limit(text, &limit) || limit.none || limit.period_us != 0u
        || limit.amount > INT64_MAX) {
        return HWLINE_UNKNOWN;
    }
    current = (int64_t)(limit.amount / HWOTHERS_KIB);
    if (!hwread_file(reader, group, "memory.stat", &text)) {
        return HWLINE_UNKNOWN;
    }
    cache = hwothers_add_cache(text, "active_file", cache);
    cache = hwothers_add_cache(text, "inactive_file", cache);
    cache = hwothers_add_cache(text, "slab_reclaimable", cache);
    return hwparts_room(current, cache);
}

void hwothers_take_shot(hwothers *others, hwothers_shot *shot) {
    const hwlevel_set *set = &others->loop->set;
    shot->count = 0;
    shot->truncated = false;
    shot->too_long = false;
    others->active = shot;
    for (uint32_t given_pos = 0; given_pos < set->givens && !shot->truncated; given_pos++) {
        hwothers_scan_given_ancestors(others, given_pos);
    }
    for (uint32_t cursor = 0; cursor < shot->count && !shot->truncated; cursor++) {
        core_str_t group = {shot->group[cursor].path, shot->group[cursor].path_len};
        hwothers_scan_dir(others, group, (int32_t)cursor, false);
    }
    for (uint32_t pos = 0; pos < shot->count; pos++) {
        core_str_t group = {shot->group[pos].path, shot->group[pos].path_len};
        shot->group[pos].cpu_us = hwothers_read_cpu(&others->loop->reader, group);
        shot->group[pos].mem_kib = hwothers_read_mem(&others->loop->reader, group);
    }
}

static int64_t hwothers_find_before(const hwothers_shot *before, const hwothers_group *target) {
    for (uint32_t pos = 0; pos < before->count; pos++) {
        const hwothers_group *entry = &before->group[pos];
        if (entry->path_len == target->path_len && memcmp(entry->path, target->path, target->path_len) == 0) {
            return entry->cpu_us;
        }
    }
    return HWLINE_UNKNOWN;
}

static bool hwothers_over_80(int64_t part, int64_t whole) {
    int64_t fifth;
    int64_t rest;
    if (part <= 0 || whole <= 0) {
        return false;
    }
    fifth = whole / 5;
    rest = whole % 5;
    return part > fifth * 4 + (rest * 4) / 5;
}

static bool hwothers_better(const hwothers_shot *shot, const int64_t *values, uint32_t left, uint32_t right) {
    if (values[left] != values[right]) {
        return values[left] > values[right];
    }
    return strcmp(shot->group[left].path, shot->group[right].path) < 0;
}

static void hwothers_insert_top(const hwothers_shot *shot, const int64_t *values, hwothers_rank *rank, uint32_t candidate) {
    uint32_t place = rank->count;
    if (place == HWOTHERS_TOP_MAX) {
        if (!hwothers_better(shot, values, candidate, rank->index[HWOTHERS_TOP_MAX - 1u])) {
            return;
        }
        place = HWOTHERS_TOP_MAX - 1u;
    } else {
        rank->count++;
    }
    while (place > 0u && hwothers_better(shot, values, candidate, rank->index[place - 1u])) {
        rank->index[place] = rank->index[place - 1u];
        place--;
    }
    rank->index[place] = candidate;
}

static void hwothers_pick_best_children(hwothers *others, const hwothers_shot *shot, const int64_t *values) {
    for (uint32_t pos = 0; pos < shot->count; pos++) {
        others->best_child[pos] = -1;
    }
    for (uint32_t pos = 0; pos < shot->count; pos++) {
        int32_t parent = shot->group[pos].parent;
        if (parent >= 0 && values[pos] > 0) {
            int32_t current = others->best_child[parent];
            if (current < 0 || values[pos] > values[current]) {
                others->best_child[parent] = (int32_t)pos;
            }
        }
    }
}

static void hwothers_rank_metric(hwothers *others, const hwothers_shot *shot, const int64_t *values, hwothers_rank *rank) {
    rank->count = 0;
    hwothers_pick_best_children(others, shot, values);
    for (uint32_t pos = 0; pos < shot->count; pos++) {
        int32_t parent = shot->group[pos].parent;
        bool ancestor_taken = parent >= 0 && (others->hidden[parent] || others->emitted[parent]);
        others->hidden[pos] = ancestor_taken;
        others->emitted[pos] = false;
        if (!ancestor_taken && values[pos] > 0) {
            int32_t best = others->best_child[pos];
            bool split = best >= 0 && hwothers_over_80(values[best], values[pos]);
            others->emitted[pos] = !split;
            if (!split) {
                hwothers_insert_top(shot, values, rank, pos);
            }
        }
    }
}

void hwothers_compute(hwothers *others, const hwothers_shot *before, const hwothers_shot *after, uint32_t span_ms) {
    for (uint32_t pos = 0; pos < after->count; pos++) {
        const hwothers_group *entry = &after->group[pos];
        int64_t start_cpu = hwothers_find_before(before, entry);
        uint64_t growth = 0;
        others->mem_kib[pos] = entry->mem_kib;
        others->cpu_mille[pos] = HWLINE_UNKNOWN;
        if (span_ms > 0u && start_cpu >= 0 && entry->cpu_us >= 0 && hwparts_grown((uint64_t)start_cpu, (uint64_t)entry->cpu_us, &growth)) {
            others->cpu_mille[pos] = (int64_t)(growth / span_ms);
        }
    }
    hwothers_rank_metric(others, after, others->cpu_mille, &others->cpu_top);
    hwothers_rank_metric(others, after, others->mem_kib, &others->mem_top);
}

static void hwothers_put_i64(core_buf_t *into, int64_t value) {
    uint64_t magnitude;
    if (value < 0) {
        core_buf_put_char(into, '-');
        magnitude = (uint64_t)(-(value + 1)) + 1u;
    } else {
        magnitude = (uint64_t)value;
    }
    core_buf_put_u64(into, magnitude);
}

static bool hwothers_write_note(hwothers *others, int64_t at_ms, const char *note) {
    core_buf_t into;
    (void)core_buf_init(&into, others->line, sizeof others->line);
    hwothers_put_i64(&into, at_ms);
    core_buf_put_char(&into, '\t');
    core_buf_put_str(&into, core_str_from_cstr(note));
    core_buf_put_str(&into, core_str_from_cstr("\t\t\n"));
    return !core_buf_overflow(&into) && others->loop->ops->write(others->loop->ctx, core_buf_str(&into));
}

static bool hwothers_write_row(hwothers *others, int64_t at_ms, const hwothers_shot *shot, uint32_t pos) {
    core_buf_t into;
    (void)core_buf_init(&into, others->line, sizeof others->line);
    hwothers_put_i64(&into, at_ms);
    core_buf_put_char(&into, '\t');
    core_buf_put(&into, shot->group[pos].path, shot->group[pos].path_len);
    core_buf_put_char(&into, '\t');
    if (others->cpu_mille[pos] >= 0) {
        core_buf_put_u64(&into, (uint64_t)others->cpu_mille[pos]);
    }
    core_buf_put_char(&into, '\t');
    if (others->mem_kib[pos] >= 0) {
        core_buf_put_u64(&into, (uint64_t)others->mem_kib[pos]);
    }
    core_buf_put_char(&into, '\n');
    return !core_buf_overflow(&into) && others->loop->ops->write(others->loop->ctx, core_buf_str(&into));
}

static bool hwothers_in_rank(const hwothers_rank *rank, uint32_t target) {
    for (uint32_t pos = 0; pos < rank->count; pos++) {
        if (rank->index[pos] == target) {
            return true;
        }
    }
    return false;
}

static bool hwothers_write_notes(hwothers *others, const hwothers_shot *after) {
    if (after->truncated && !hwothers_write_note(others, after->now.utc_ms, "more than 512 groups; only 512 read")) {
        return false;
    }
    if (after->too_long && !hwothers_write_note(others, after->now.utc_ms, "a group path was too long; output incomplete")) {
        return false;
    }
    return true;
}

bool hwothers_report(hwothers *others, const hwothers_shot *before, const hwothers_shot *after, uint32_t span_ms) {
    hwothers_compute(others, before, after, span_ms);
    for (uint32_t pos = 0; pos < others->cpu_top.count; pos++) {
        if (!hwothers_write_row(others, after->now.utc_ms, after, others->cpu_top.index[pos])) {
            return false;
        }
    }
    for (uint32_t pos = 0; pos < others->mem_top.count; pos++) {
        uint32_t item = others->mem_top.index[pos];
        if (!hwothers_in_rank(&others->cpu_top, item) && !hwothers_write_row(others, after->now.utc_ms, after, item)) {
            return false;
        }
    }
    return hwothers_write_notes(others, after);
}

static bool hwothers_step(hwothers *others, const hwothers_shot *before, hwothers_shot *after, bool *stopped) {
    hwloop *loop = others->loop;
    int64_t span_ms;
    *stopped = false;
    if (!loop->ops->wait_until(loop->ctx, before->now.steady_ms + HWOTHERS_PACE_MS)) {
        return false;
    }
    if (loop->ops->stopping(loop->ctx)) {
        *stopped = true;
        return true;
    }
    if (!loop->ops->now(loop->ctx, &after->now)) {
        return false;
    }
    hwothers_take_shot(others, after);
    span_ms = after->now.steady_ms - before->now.steady_ms;
    return span_ms > 0 && span_ms <= UINT32_MAX && hwothers_report(others, before, after, (uint32_t)span_ms);
}

static bool hwothers_run(hwothers *others, uint64_t seconds) {
    hwloop *loop = others->loop;
    uint32_t last = 0;
    int64_t start_ms;
    bool stopped = false;
    if (!loop->ops->now(loop->ctx, &others->shots[0].now)) {
        return false;
    }
    hwothers_take_shot(others, &others->shots[0]);
    start_ms = others->shots[0].now.steady_ms;
    for (uint64_t passed = 0; (seconds == 0u || passed < seconds) && !stopped; last = 1u - last) {
        hwothers_shot *after = &others->shots[1u - last];
        if (!hwothers_step(others, &others->shots[last], after, &stopped)) {
            return false;
        }
        passed = (uint64_t)((after->now.steady_ms - start_ms) / HWOTHERS_SECOND_MS);
    }
    return true;
}

int hwothers_main(int count, char **arguments, hwothers *others) {
    uint64_t seconds = 0;
    hwlevel_rc found;
    if (count != HWOTHERS_ARGUMENTS || strcmp(arguments[1], "others") != 0) {
        return hwprint_end(others->loop, HWPRINT_REFUSED, "usage: hwmeter others SECONDS GROUPS\n");
    }
    if (!core_parse_u64(core_str_from_cstr(arguments[2]), &seconds)) {
        return hwprint_end(others->loop, HWPRINT_REFUSED, "hwmeter: SECONDS is a number, 0 for no end\n");
    }
    found = hwread_levels(&others->loop->reader, core_str_from_cstr(arguments[3]), &others->loop->set);
    if (found != HWLEVEL_OK) {
        return hwprint_end(others->loop, HWPRINT_REFUSED, hwothers_reasons[found]);
    }
    if (!others->loop->ops->write(others->loop->ctx, core_str_from_cstr("time\tgroup\tcpu_mille\tmem_kib\n"))) {
        return hwprint_end(others->loop, HWPRINT_BROKEN, "hwmeter: a clock or the output failed\n");
    }
    return hwothers_run(others, seconds) ? HWPRINT_DONE
                                         : hwprint_end(others->loop, HWPRINT_BROKEN, "hwmeter: a clock or the output failed\n");
}
