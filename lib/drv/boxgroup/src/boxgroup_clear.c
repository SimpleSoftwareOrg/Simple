#include <errno.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxgroup/src/boxgroup_parts.h"

enum { BOXGROUP_STEPS = BOXGROUP_PATH_BYTES };

static bool boxgroup_name_plain(core_str_t name) {
    return memchr(name.ptr, '/', name.len) == NULL && memchr(name.ptr, '\0', name.len) == NULL && !core_str_eq(name, core_str_from_cstr("."))
        && !core_str_eq(name, core_str_from_cstr(".."));
}

static bool boxgroup_go_down(boxgroup *group, int64_t length) {
    core_str_t name = {group->text, 0};
    size_t used = strlen(group->path);
    core_buf_t rest;
    if (length >= BOXGROUP_NAME_BYTES) {
        return false;
    }
    name.len = (size_t)length;
    if (!boxgroup_name_plain(name) || !core_buf_init(&rest, group->path + used, sizeof group->path - used)) {
        return false;
    }
    core_buf_put_char(&rest, '/');
    core_buf_put_str(&rest, name);
    return !core_buf_overflow(&rest);
}

static boxgroup_rc boxgroup_remove_one(boxgroup *group, bool killed) {
    const boxgroup_config *config = &group->config;
    int64_t removed = config->sys->remove(config->sys_ctx, group->path);
    if (removed >= 0 || removed == -ENOENT) {
        return BOXGROUP_OK;
    }
    return removed == -EBUSY && killed ? BOXGROUP_BUSY : BOXGROUP_FAILED;
}

static boxgroup_rc boxgroup_remove_tree(boxgroup *group, bool killed) {
    const boxgroup_config *config = &group->config;
    memcpy(group->path, group->folder, sizeof group->path);
    for (uint32_t step = 0; step < BOXGROUP_STEPS; step++) {
        int64_t inner = config->sys->list(config->sys_ctx, group->path, group->text, BOXGROUP_NAME_BYTES);
        boxgroup_rc removed;
        if (inner > 0 && boxgroup_go_down(group, inner)) {
            continue;
        }
        removed = inner == 0 || inner == -ENOENT ? boxgroup_remove_one(group, killed) : BOXGROUP_FAILED;
        if (removed != BOXGROUP_OK || strcmp(group->path, group->folder) == 0) {
            return removed;
        }
        *strrchr(group->path, '/') = '\0';
    }
    return BOXGROUP_BUSY;
}

boxgroup_rc boxgroup_clear(boxgroup *group) {
    bool killed = boxgroup_put(group, core_str_from_cstr(group->folder), "cgroup.kill", core_str_from_cstr("1"));
    return boxgroup_remove_tree(group, killed);
}
