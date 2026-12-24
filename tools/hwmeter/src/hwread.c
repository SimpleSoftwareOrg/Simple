#include "tools/hwmeter/hwread.h"

#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/hwmeter/hwparts.h"

enum { HWREAD_TICK_US = 10000, HWREAD_WORD_BITS = 64, HWREAD_KIB = 1024, HWREAD_THREAD = 1000 };

typedef enum hwread_state { HWREAD_READ = 0, HWREAD_ABSENT, HWREAD_FAILED } hwread_state;

typedef struct hwread_field {
    const char *file;
    const char *key;
    hwread_value place;
    int64_t unit;
} hwread_field;

static const core_str_t hwread_proc = {NULL, 0};

static const hwread_field hwread_machine_fields[] = {
    {"meminfo", "MemTotal", HWREAD_MEM_LIMIT, 1},
    {"meminfo", "MemAvailable", HWREAD_MEM_USE, 1},
    {"meminfo", "Active(file)", HWREAD_MEM_CACHE, 1},
    {"meminfo", "Inactive(file)", HWREAD_MEM_CACHE, 1},
    {"meminfo", "SReclaimable", HWREAD_MEM_CACHE, 1},
    {"meminfo", "Shmem", HWREAD_MEM_TMPFS, 1},
    {"meminfo", "SwapTotal", HWREAD_SWAP_LIMIT, 1},
    {"meminfo", "SwapFree", HWREAD_SWAP_USE, 1},
    {"pressure/cpu", NULL, HWREAD_CPU_WAIT_US, 1},
    {"pressure/memory", NULL, HWREAD_MEM_WAIT_US, 1},
    {"pressure/io", NULL, HWREAD_IO_WAIT_US, 1},
    {NULL, NULL, HWREAD_VALUES, 1},
};

static const hwread_field hwread_group_fields[] = {
    {"cpu.stat", "usage_usec", HWREAD_CPU_US, 1},
    {"cpu.stat", "nr_periods", HWREAD_CPU_PERIODS, 1},
    {"cpu.stat", "nr_throttled", HWREAD_CPU_HELD, 1},
    {"memory.stat", "active_file", HWREAD_MEM_CACHE, HWREAD_KIB},
    {"memory.stat", "inactive_file", HWREAD_MEM_CACHE, HWREAD_KIB},
    {"memory.stat", "slab_reclaimable", HWREAD_MEM_CACHE, HWREAD_KIB},
    {"memory.stat", "shmem", HWREAD_MEM_TMPFS, HWREAD_KIB},
    {"cpu.pressure", NULL, HWREAD_CPU_WAIT_US, 1},
    {"memory.pressure", NULL, HWREAD_MEM_WAIT_US, 1},
    {"io.pressure", NULL, HWREAD_IO_WAIT_US, 1},
    {NULL, NULL, HWREAD_VALUES, 1},
};

static hwread_state hwread_text(hwread *reader, core_str_t group, const char *file, core_str_t *text) {
    core_buf_t into;
    int64_t length;
    (void)core_buf_init(&into, reader->path, sizeof reader->path);
    core_buf_put_str(&into, core_str_from_cstr(group.len == 0u ? "/proc" : "/sys/fs/cgroup"));
    core_buf_put(&into, group.ptr, group.len > 1u ? group.len : 0u);
    core_buf_put_char(&into, '/');
    core_buf_put_str(&into, core_str_from_cstr(file));
    *text = (core_str_t){NULL, 0};
    length = core_buf_overflow(&into) ? -ENAMETOOLONG : reader->ops->read_text(reader->ctx, reader->path, reader->text, HWREAD_TEXT_MAX);
    if (length < 0 || length >= HWREAD_TEXT_MAX) {
        return length == -ENOENT ? HWREAD_ABSENT : HWREAD_FAILED;
    }
    *text = (core_str_t){reader->text, (size_t)length};
    return HWREAD_READ;
}

bool hwread_file(hwread *reader, core_str_t group, const char *file, core_str_t *text) {
    return hwread_text(reader, group, file, text) == HWREAD_READ;
}

static hwread_state hwread_optional(hwread *reader, core_str_t group, const char *file, core_str_t *text) {
    hwread_state state = hwread_text(reader, group, file, text);
    if (state == HWREAD_ABSENT && hwread_text(reader, group, "cgroup.controllers", text) != HWREAD_READ) {
        return HWREAD_FAILED;
    }
    return state;
}

static int64_t hwread_amount(core_str_t text, uint64_t unit, bool with_period) {
    kernlimit limit;
    if (!kernkeys_limit(text, &limit) || (limit.period_us != 0u) != with_period || limit.amount > INT64_MAX / HWREAD_THREAD) {
        return HWLINE_UNKNOWN;
    }
    if (limit.none) {
        return INT64_MAX;
    }
    return (int64_t)(with_period ? limit.amount * unit / limit.period_us : limit.amount / unit);
}

static int64_t hwread_limit(hwread *reader, core_str_t group, const char *file) {
    core_str_t text;
    hwread_state state = hwread_optional(reader, group, file, &text);
    bool cpu = strcmp(file, "cpu.max") == 0;
    if (state == HWREAD_ABSENT) {
        return INT64_MAX;
    }
    return state == HWREAD_READ ? hwread_amount(text, cpu ? HWREAD_THREAD : HWREAD_KIB, cpu) : HWLINE_UNKNOWN;
}

static int64_t hwread_use(hwread *reader, core_str_t group, const char *file) {
    core_str_t text;
    int64_t amount = hwread_text(reader, group, file, &text) == HWREAD_READ ? hwread_amount(text, HWREAD_KIB, false) : HWLINE_UNKNOWN;
    return amount == INT64_MAX ? HWLINE_UNKNOWN : amount;
}

static int64_t hwread_value_of(core_str_t text, const hwread_field *field) {
    uint64_t value = 0;
    bool found = field->key == NULL ? kernkeys_pressure(text, core_str_from_cstr("some"), &value)
                                    : kernkeys_find(text, core_str_from_cstr(field->key), &value);
    return found && value <= INT64_MAX / HWREAD_KIB ? (int64_t)value / field->unit : HWLINE_UNKNOWN;
}

static void hwread_fields(hwread *reader, core_str_t group, const hwread_field *fields, hwread_group *into) {
    core_str_t text;
    memset(into, UINT8_MAX, sizeof *into);
    for (const hwread_field *field = fields; field->file != NULL; field++) {
        int64_t *place = &into->value[field->place];
        bool more = field != fields && field[-1].place == field->place;
        int64_t value;
        if (field == fields || strcmp(field->file, field[-1].file) != 0) {
            (void)hwread_text(reader, group, field->file, &text);
        }
        value = hwread_value_of(text, field);
        if (value < 0 || !more) {
            *place = value;
        } else if (*place >= 0) {
            *place += value;
        }
    }
}

static void hwread_one(hwread *reader, core_str_t group, hwread_group *into) {
    int64_t high = hwread_limit(reader, group, "memory.high");
    int64_t highest = hwread_limit(reader, group, "memory.max");
    int64_t current = hwread_use(reader, group, "memory.current");
    hwread_fields(reader, group, hwread_group_fields, into);
    into->value[HWREAD_CPU_LIMIT] = hwread_limit(reader, group, "cpu.max");
    into->value[HWREAD_MEM_LIMIT] = high < highest ? high : highest;
    into->value[HWREAD_MEM_USE] = hwparts_room(current, into->value[HWREAD_MEM_CACHE]);
    into->value[HWREAD_SWAP_LIMIT] = hwread_limit(reader, group, "memory.swap.max");
    into->value[HWREAD_SWAP_USE] = hwread_use(reader, group, "memory.swap.current");
}

hwlevel_rc hwread_levels(hwread *reader, core_str_t given, hwlevel_set *set) {
    core_str_t text;
    core_str_t own;
    hwlevel_rc result;
    if (hwread_text(reader, hwread_proc, "self/cgroup", &text) != HWREAD_READ || !kernkeys_own_group(text, &own)) {
        return HWLEVEL_NO_OWN;
    }
    result = hwlevel_find(own, given, set);
    if (result != HWLEVEL_OK) {
        return result;
    }
    own = core_str_from_cstr(set->own);
    return hwread_text(reader, own, "cgroup.controllers", &text) == HWREAD_READ ? HWLEVEL_OK : HWLEVEL_NO_OWN;
}

static bool hwread_allowed(hwread *reader, const hwlevel_set *set, kerncpus *allowed) {
    hwread_state state = HWREAD_ABSENT;
    core_str_t text;
    for (uint32_t left = set->groups; left > 0u && state == HWREAD_ABSENT; left--) {
        state = hwread_optional(reader, set->group[left - 1u], "cpuset.cpus.effective", &text);
    }
    return state == HWREAD_ABSENT || (state == HWREAD_READ && kernkeys_cpus(text, allowed));
}

static bool hwread_add_row(hwshot *shot, const kerncpu_row *row, uint64_t *ticks) {
    uint64_t bit = UINT64_C(1) << (row->cpu % HWREAD_WORD_BITS);
    uint32_t word = row->cpu / HWREAD_WORD_BITS;
    if (row->all || (row->cpu < KERNKEYS_CPUS_MAX && shot->allowed.count > 0u && (shot->allowed.word[word] & bit) == 0u)) {
        return true;
    }
    if (row->cpu >= KERNKEYS_CPUS_MAX || (shot->threads.word[word] & bit) != 0u) {
        return false;
    }
    shot->threads.word[word] |= bit;
    shot->threads.count++;
    *ticks += row->ticks[KERNCPU_USER] + row->ticks[KERNCPU_NICE] + row->ticks[KERNCPU_SYSTEM] + row->ticks[KERNCPU_IRQ]
        + row->ticks[KERNCPU_SOFTIRQ] + row->ticks[KERNCPU_STEAL];
    return true;
}

static bool hwread_rows(hwread *reader, hwshot *shot, uint64_t *ticks) {
    core_str_t text;
    kernrows rows;
    kerncpu_row row;
    if (hwread_text(reader, hwread_proc, "stat", &text) != HWREAD_READ) {
        return false;
    }
    kerntables_open(&rows, text);
    while (kerntables_cpu(&rows, &row)) {
        if (!hwread_add_row(shot, &row, ticks)) {
            return false;
        }
    }
    return !rows.broken && rows.rest.len > 0u && shot->threads.count > 0u
        && (shot->allowed.count == 0u || shot->allowed.count == shot->threads.count);
}

static void hwread_machine(hwread *reader, const hwlevel_set *set, hwshot *shot) {
    int64_t *value = shot->level[0].value;
    uint64_t ticks = 0;
    hwread_fields(reader, hwread_proc, hwread_machine_fields, &shot->level[0]);
    value[HWREAD_MEM_USE] = hwparts_room(value[HWREAD_MEM_LIMIT], value[HWREAD_MEM_USE]);
    value[HWREAD_SWAP_USE] = hwparts_room(value[HWREAD_SWAP_LIMIT], value[HWREAD_SWAP_USE]);
    if (hwread_allowed(reader, set, &shot->allowed) && hwread_rows(reader, shot, &ticks) && ticks <= INT64_MAX / HWREAD_TICK_US) {
        value[HWREAD_CPU_LIMIT] = (int64_t)shot->threads.count * HWREAD_THREAD;
        value[HWREAD_CPU_US] = (int64_t)(ticks * HWREAD_TICK_US);
    }
}

static void hwread_given(hwread *reader, const hwlevel_set *set, uint32_t place, hwshot *shot) {
    for (uint32_t index = 0; index < set->groups; index++) {
        if (core_str_eq(set->group[index], set->given[place])) {
            shot->given[place] = shot->level[index + 1u];
            return;
        }
    }
    hwread_one(reader, set->given[place], &shot->given[place]);
}

void hwread_shot(hwread *reader, const hwlevel_set *set, hwshot *shot) {
    core_str_t text;
    memset(shot, 0, sizeof *shot);
    shot->levels = set->groups + 1u;
    shot->givens = set->givens;
    shot->whole = hwread_text(reader, set->group[0], "memory.current", &text) == HWREAD_ABSENT ? 0u : 1u;
    hwread_machine(reader, set, shot);
    for (uint32_t index = 0; index < set->groups; index++) {
        hwread_one(reader, set->group[index], &shot->level[index + 1u]);
    }
    for (uint32_t index = 0; index < set->givens; index++) {
        hwread_given(reader, set, index, shot);
    }
}
