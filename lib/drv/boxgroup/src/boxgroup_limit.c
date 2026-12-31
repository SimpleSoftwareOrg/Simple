#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxgroup/src/boxgroup_parts.h"

enum { BOXGROUP_VALUE_BYTES = 128, BOXGROUP_VALUES = 7 };

typedef struct boxgroup_value {
    boxgroup_limit limit;
    const char *file;
    const char *first;
    const char *second;
} boxgroup_value;

bool boxgroup_path(boxgroup *group, core_str_t folder, const char *file) {
    core_buf_t path;
    if (!core_buf_init(&path, group->path, sizeof group->path)) {
        return false;
    }
    core_buf_put_str(&path, folder);
    core_buf_put_char(&path, '/');
    core_buf_put_str(&path, core_str_from_cstr(file));
    return !core_buf_overflow(&path);
}

bool boxgroup_put(boxgroup *group, core_str_t folder, const char *file, core_str_t text) {
    const boxgroup_config *config = &group->config;
    int64_t written;
    if (!boxgroup_path(group, folder, file)) {
        return false;
    }
    written = config->sys->write(config->sys_ctx, group->path, text);
    return written >= 0 && (uint64_t)written == text.len;
}

typedef struct boxgroup_ctrl {
    const char *name;
    uint32_t bit;
} boxgroup_ctrl;

void boxgroup_hand_down(boxgroup *group) {
    static const boxgroup_ctrl controllers[] = {
        {"+memory", BOXGROUP_CTRL_MEMORY},
        {"+cpu", BOXGROUP_CTRL_CPU},
        {"+io", BOXGROUP_CTRL_IO},
        {"+pids", BOXGROUP_CTRL_PIDS},
    };
    uint32_t missed = 0;
    for (size_t place = 0; place < sizeof controllers / sizeof controllers[0]; place++) {
        if (!boxgroup_put(group, group->config.parent, "cgroup.subtree_control", core_str_from_cstr(controllers[place].name))) {
            missed |= controllers[place].bit;
        }
    }
    group->not_handed_down = missed;
}

uint32_t boxgroup_asked(const boxgroup_limits *limits) {
    uint32_t asked = limits->memory_bytes > 0 ? BOXGROUP_MEMORY : 0u;
    asked |= limits->cpu_weight > 0 ? BOXGROUP_WEIGHT : 0u;
    asked |= limits->disk_operations > 0 ? BOXGROUP_OPERATIONS : 0u;
    asked |= limits->written_bytes > 0 ? BOXGROUP_WRITTEN : 0u;
    asked |= limits->processes > 0 ? BOXGROUP_PROCESSES : 0u;
    return asked;
}

static void boxgroup_put_disk(core_buf_t *text, const boxgroup_limits *limits) {
    core_buf_put_u64(text, limits->disk_major);
    core_buf_put_char(text, ':');
    core_buf_put_u64(text, limits->disk_minor);
}

static bool boxgroup_set(boxgroup *group, const boxgroup_value *value, uint64_t number) {
    char store[BOXGROUP_VALUE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, store, sizeof store)) {
        return false;
    }
    if (value->first != NULL) {
        boxgroup_put_disk(&text, &group->config.limits);
        core_buf_put_str(&text, core_str_from_cstr(value->first));
    }
    core_buf_put_u64(&text, number);
    if (value->second != NULL) {
        core_buf_put_str(&text, core_str_from_cstr(value->second));
        core_buf_put_u64(&text, number);
    }
    return !core_buf_overflow(&text) && boxgroup_put(group, core_str_from_cstr(group->folder), value->file, core_buf_str(&text));
}

static const boxgroup_value boxgroup_values[BOXGROUP_VALUES] = {
    {BOXGROUP_MEMORY, "memory.swap.max", NULL, NULL},
    {BOXGROUP_MEMORY, "memory.oom.group", NULL, NULL},
    {BOXGROUP_MEMORY, "memory.max", NULL, NULL},
    {BOXGROUP_WEIGHT, "cpu.weight", NULL, NULL},
    {BOXGROUP_OPERATIONS, "io.max", " riops=", " wiops="},
    {BOXGROUP_WRITTEN, "io.max", " wbps=", NULL},
    {BOXGROUP_PROCESSES, "pids.max", NULL, NULL},
};

uint32_t boxgroup_set_limits(boxgroup *group) {
    const boxgroup_limits *limits = &group->config.limits;
    const uint64_t numbers[BOXGROUP_VALUES] = {
        0, 1, limits->memory_bytes, limits->cpu_weight, limits->disk_operations, limits->written_bytes, limits->processes,
    };
    const uint32_t asked = boxgroup_asked(limits);
    uint32_t failed = 0;
    for (size_t place = 0; place < BOXGROUP_VALUES; place++) {
        if ((asked & boxgroup_values[place].limit) != 0 && !boxgroup_set(group, &boxgroup_values[place], numbers[place])) {
            failed |= boxgroup_values[place].limit;
        }
    }
    return failed;
}
