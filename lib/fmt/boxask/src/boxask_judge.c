#include "lib/fmt/boxask/src/boxask_judge.h"

#include <stddef.h>

#include "lib/fmt/boxask/src/boxask_check.h"

static const char judge_slash[] = "/";
static const char judge_socket[] = ".sock";
static const char *const judge_closed[] = {
    "/home", "/root", "/run", "/var/run", "/var/lib/docker", "/var/lib/containerd", "/proc", "/sys", "/dev", "/etc", "/boot", "/usr",
};

const boxask_start *boxask_start_of(const boxask *ask, const boxask_policy *policy) {
    for (uint32_t index = 0; index < policy->start_count; index++) {
        const boxask_start *start = &policy->starts[index];
        if (core_str_eq(start->image, ask->image) && core_str_eq(start->program, ask->command[0])) return start;
    }
    return NULL;
}

static bool names_a_socket(core_str_t path) {
    core_str_t part;
    bool more = true;
    while (more) {
        more = core_str_split_once(path, core_str_from_cstr(judge_slash), &part, &path);
        if (boxask_ends(part, judge_socket)) return true;
    }
    return false;
}

static bool is_closed(core_str_t path) {
    for (size_t index = 0; index < sizeof judge_closed / sizeof judge_closed[0]; index++) {
        core_str_t closed = core_str_from_cstr(judge_closed[index]);
        if (boxask_within(path, closed) || boxask_within(closed, path)) return true;
    }
    return names_a_socket(path);
}

static bool holds_a_root(const boxask_policy *policy, core_str_t path) {
    for (uint32_t index = 0; index < policy->root_count; index++) {
        if (boxask_within(policy->roots[index].path, path)) return true;
    }
    return false;
}

static const boxask_root *root_of(const boxask_policy *policy, core_str_t path) {
    const boxask_root *nearest = NULL;
    for (uint32_t index = 0; index < policy->root_count; index++) {
        const boxask_root *root = &policy->roots[index];
        if (!boxask_within(path, root->path)) continue;
        if (nearest == NULL || root->path.len > nearest->path.len) nearest = root;
    }
    return nearest;
}

static boxask_refusal judge_folder(const boxask_folder *folder, const boxask_policy *policy, bool online) {
    const boxask_root *root = root_of(policy, folder->from);
    if (holds_a_root(policy, folder->from)) return BOXASK_OTHER_FOLDER;
    if (root == NULL || is_closed(folder->from)) return BOXASK_OTHER_FOLDER;
    if (folder->writable && root->reach != BOXASK_WRITE) return BOXASK_ONLY_READ;
    return online && root->reach == BOXASK_OFFLINE ? BOXASK_ONLY_OFFLINE : BOXASK_FINE;
}

static boxask_refusal judge_folders(const boxask *ask, const boxask_policy *policy, bool online) {
    boxask_refusal refusal = BOXASK_FINE;
    for (uint32_t index = 0; refusal == BOXASK_FINE && index < ask->folder_count; index++) {
        refusal = judge_folder(&ask->folders[index], policy, online);
    }
    return refusal;
}

static boxask_refusal judge_sockets(const boxask *ask, const boxask_policy *policy) {
    for (uint32_t index = 0; index < ask->socket_count; index++) {
        uint32_t place = 0;
        while (place < policy->socket_count && !core_str_eq(policy->sockets[place], ask->sockets[index].from)) place++;
        if (place == policy->socket_count) return BOXASK_OTHER_SOCKET;
    }
    return BOXASK_FINE;
}

static boxask_refusal judge_numbers(const boxask *ask, const boxask_policy *policy) {
    if (ask->numbers[BOXASK_USER] != policy->numbers[BOXASK_USER]) return BOXASK_OTHER_USER;
    if (ask->numbers[BOXASK_GROUP] != policy->numbers[BOXASK_GROUP]) return BOXASK_OTHER_USER;
    for (uint32_t index = BOXASK_PROCESSOR; index < BOXASK_NUMBERS; index++) {
        if (ask->numbers[index] > policy->numbers[index]) return BOXASK_OVER_LIMIT;
    }
    return BOXASK_FINE;
}

static boxask_refusal judge_scratch(const boxask *ask, const boxask_start *start) {
    for (uint32_t index = 0; start->scratch_bytes > 0u && index < ask->folder_count + ask->socket_count; index++) {
        if (core_str_eq(boxask_place(ask, index), start->scratch)) return BOXASK_TWICE;
    }
    return BOXASK_FINE;
}

boxask_refusal boxask_judge(const boxask *ask, const boxask_policy *policy) {
    boxask_refusal refusal = boxask_check(ask);
    const boxask_start *start;
    if (refusal != BOXASK_FINE) return refusal;
    start = boxask_start_of(ask, policy);
    if (start == NULL) return BOXASK_OTHER_IMAGE;
    refusal = judge_numbers(ask, policy);
    refusal = refusal == BOXASK_FINE ? judge_folders(ask, policy, start->online) : refusal;
    refusal = refusal == BOXASK_FINE ? judge_sockets(ask, policy) : refusal;
    return refusal == BOXASK_FINE ? judge_scratch(ask, start) : refusal;
}
