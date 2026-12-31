#include <errno.h>
#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/drv/boxgroup/src/boxgroup_parts.h"

enum { BOXGROUP_LONGEST_FILE = 32 };

static const char boxgroup_kills[] = "oom_kill ";

static bool boxgroup_sys_whole(const boxgroup_sys *sys) {
    return sys != NULL && sys->make != NULL && sys->remove != NULL && sys->write != NULL && sys->read != NULL && sys->list != NULL;
}

static bool boxgroup_name_folder(boxgroup *group, const attemptfile_key *key) {
    char name[ATTEMPTFILE_NAME_BYTES];
    core_str_t parent = group->config.parent;
    core_str_t stem;
    if (!attemptfile_name_write(name, key, ATTEMPTFILE_SPEC) || !core_str_split_once(core_str_from_cstr(name), core_str_from_cstr("."), &stem, NULL)) {
        return false;
    }
    if (parent.len == 0) {
        return true;
    }
    name[stem.len] = '\0';
    if (parent.ptr[0] != '/' || !boxgroup_path(group, parent, name) || strlen(group->path) + BOXGROUP_LONGEST_FILE > sizeof group->path) {
        return false;
    }
    memcpy(group->folder, group->path, sizeof group->folder);
    return true;
}

bool boxgroup_init(boxgroup *group, const boxgroup_config *config, const attemptfile_key *key) {
    if (group == NULL || config == NULL || key == NULL || !boxgroup_sys_whole(config->sys)) {
        return false;
    }
    memset(group, 0, sizeof *group);
    group->config = *config;
    return boxgroup_name_folder(group, key);
}

static bool boxgroup_step_back(boxgroup *group) {
    return boxgroup_put(group, group->config.parent, "keepers/cgroup.procs", core_str_from_cstr("0"));
}

static bool boxgroup_handed_over(boxgroup *group) {
    const boxgroup_config *config = &group->config;
    int64_t made;
    if (group->folder[0] == '\0' || !boxgroup_path(group, config->parent, "cgroup.controllers")
        || config->sys->read(config->sys_ctx, group->path, group->text, sizeof group->text) < 0) {
        return false;
    }
    if (!boxgroup_path(group, config->parent, "keepers")) {
        return false;
    }
    made = config->sys->make(config->sys_ctx, group->path);
    return (made >= 0 || made == -EEXIST) && boxgroup_step_back(group);
}

static boxgroup_rc boxgroup_make(boxgroup *group) {
    const boxgroup_config *config = &group->config;
    int64_t made = config->sys->make(config->sys_ctx, group->folder);
    if (made == -EEXIST) {
        boxgroup_rc cleared = boxgroup_clear(group);
        if (cleared != BOXGROUP_OK) {
            return cleared;
        }
        made = config->sys->make(config->sys_ctx, group->folder);
    }
    return made >= 0 ? BOXGROUP_OK : BOXGROUP_FAILED;
}

static boxgroup_rc boxgroup_make_limited(boxgroup *group) {
    boxgroup_rc made;
    boxgroup_hand_down(group);
    made = boxgroup_make(group);
    if (made != BOXGROUP_OK) {
        return made;
    }
    group->not_limited = boxgroup_set_limits(group);
    if (group->config.must && group->not_limited != 0) {
        group->left_behind = boxgroup_clear(group) != BOXGROUP_OK;
        return BOXGROUP_NOT_LIMITED;
    }
    group->made = true;
    return BOXGROUP_OK;
}

boxgroup_rc boxgroup_open(boxgroup *group) {
    boxgroup_rc result = group->config.must ? BOXGROUP_NOT_LIMITED : BOXGROUP_OK;
    if (group->opened) {
        return BOXGROUP_WRONG_CALL;
    }
    group->left_behind = false;
    group->not_handed_down = 0;
    group->not_limited = boxgroup_asked(&group->config.limits);
    if (boxgroup_handed_over(group)) {
        result = boxgroup_make_limited(group);
    }
    group->opened = result == BOXGROUP_OK;
    return result;
}

boxgroup_rc boxgroup_enter(boxgroup *group) {
    if (!group->opened) {
        return BOXGROUP_WRONG_CALL;
    }
    return !group->made || boxgroup_put(group, core_str_from_cstr(group->folder), "cgroup.procs", core_str_from_cstr("0")) ? BOXGROUP_OK : BOXGROUP_FAILED;
}

boxgroup_rc boxgroup_leave(boxgroup *group) {
    if (!group->opened) {
        return BOXGROUP_WRONG_CALL;
    }
    return !group->made || boxgroup_step_back(group) ? BOXGROUP_OK : BOXGROUP_FAILED;
}

static bool boxgroup_was_killed(core_str_t rest) {
    core_str_t line;
    uint64_t count;
    while (rest.len > 0) {
        core_str_halve(rest, core_str_from_cstr("\n"), &line, &rest);
        if (core_str_starts_with(line, core_str_from_cstr(boxgroup_kills))) {
            core_str_t digits = {line.ptr + strlen(boxgroup_kills), line.len - strlen(boxgroup_kills)};
            return core_parse_u64(digits, &count) && count > 0;
        }
    }
    return false;
}

static bool boxgroup_has_none(const boxgroup *group) {
    return group->folder[0] == '\0' || (group->opened && !group->made);
}

attemptfile_cause boxgroup_cause(boxgroup *group) {
    const boxgroup_config *config = &group->config;
    int64_t got;
    if (boxgroup_has_none(group) || !boxgroup_path(group, core_str_from_cstr(group->folder), "memory.events")) {
        return ATTEMPTFILE_CAUSE_NONE;
    }
    got = config->sys->read(config->sys_ctx, group->path, group->text, sizeof group->text);
    if (got < 0 || (uint64_t)got > sizeof group->text) {
        return ATTEMPTFILE_CAUSE_NONE;
    }
    return boxgroup_was_killed((core_str_t){group->text, (size_t)got}) ? ATTEMPTFILE_CAUSE_MEMORY : ATTEMPTFILE_CAUSE_NONE;
}

static boxgroup_rc boxgroup_end(boxgroup *group) {
    const boxgroup_config *config = &group->config;
    if (boxgroup_has_none(group)) {
        return BOXGROUP_OK;
    }
    if (boxgroup_handed_over(group)) {
        return boxgroup_clear(group);
    }
    return config->sys->list(config->sys_ctx, group->folder, group->text, BOXGROUP_NAME_BYTES) == -ENOENT ? BOXGROUP_OK : BOXGROUP_FAILED;
}

boxgroup_rc boxgroup_close(boxgroup *group) {
    boxgroup_rc ended = boxgroup_end(group);
    if (ended == BOXGROUP_OK) {
        group->opened = false;
        group->made = false;
    }
    return ended;
}
