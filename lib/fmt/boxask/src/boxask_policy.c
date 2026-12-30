#include <string.h>

#include "lib/fmt/boxask/boxask.h"
#include "lib/fmt/boxask/src/boxask_check.h"
#include "lib/fmt/boxask/src/boxask_line.h"

typedef struct policy_root_mark {
    const char *mark;
    boxask_reach reach;
} policy_root_mark;

static const char policy_head[] = "boxpolicy 1";
static const char policy_client[] = "client ";
static const char policy_disk[] = "disk ";
static const char policy_socket[] = "socket ";
static const char policy_online[] = "start bridge ";
static const char policy_offline[] = "start none ";
static const char policy_scratch[] = "scratch ";
static const char policy_end[] = "end";
static const char policy_devices[] = "/dev/";
static const char policy_tail[] = ".sock";
static const char *const policy_never[] = {"/docker.sock", "/containerd.sock", "/podman.sock"};
static const policy_root_mark policy_marks[] = {{"read ", BOXASK_READ}, {"write ", BOXASK_WRITE}, {"offline ", BOXASK_OFFLINE}};

static bool is_disk(core_str_t disk) {
    return boxask_is_path(disk) && core_str_starts_with(disk, core_str_from_cstr(policy_devices));
}

static bool is_socket(core_str_t socket) {
    for (size_t index = 0; index < sizeof policy_never / sizeof policy_never[0]; index++) {
        if (boxask_ends(socket, policy_never[index])) return false;
    }
    return boxask_is_path(socket) && boxask_ends(socket, policy_tail);
}

static boxask_refusal take_disks(boxask_policy *policy, core_str_t *rest) {
    core_str_t value;
    while (boxask_line(rest, policy_disk, &value)) {
        if (policy->disk_count == BOXASK_DISKS) return BOXASK_TOO_MANY;
        if (!is_disk(value)) return BOXASK_BAD_PATH;
        policy->disks[policy->disk_count] = value;
        policy->disk_count++;
    }
    return policy->disk_count > 0u ? BOXASK_FINE : BOXASK_NO_FORM;
}

static bool take_root(core_str_t *rest, boxask_root *root) {
    for (size_t index = 0; index < sizeof policy_marks / sizeof policy_marks[0]; index++) {
        if (!boxask_line(rest, policy_marks[index].mark, &root->path)) continue;
        root->reach = policy_marks[index].reach;
        return true;
    }
    return false;
}

static boxask_refusal add_root(boxask_policy *policy, const boxask_root *root) {
    if (policy->root_count == BOXASK_ROOTS) return BOXASK_TOO_MANY;
    if (!boxask_is_path(root->path)) return BOXASK_BAD_PATH;
    for (uint32_t index = 0; index < policy->root_count; index++) {
        if (core_str_eq(policy->roots[index].path, root->path)) return BOXASK_TWICE;
    }
    policy->roots[policy->root_count] = *root;
    policy->root_count++;
    return BOXASK_FINE;
}

static boxask_refusal take_roots(boxask_policy *policy, core_str_t *rest) {
    boxask_refusal refusal = BOXASK_FINE;
    boxask_root root;
    while (refusal == BOXASK_FINE && take_root(rest, &root)) refusal = add_root(policy, &root);
    return refusal;
}

static boxask_refusal take_sockets(boxask_policy *policy, core_str_t *rest) {
    core_str_t value;
    while (boxask_line(rest, policy_socket, &value)) {
        if (policy->socket_count == BOXASK_SOCKETS) return BOXASK_TOO_MANY;
        if (!is_socket(value)) return BOXASK_BAD_PATH;
        policy->sockets[policy->socket_count] = value;
        policy->socket_count++;
    }
    return BOXASK_FINE;
}

static bool take_start(core_str_t *rest, boxask_start *start) {
    core_str_t value = {0};
    *start = (boxask_start){0};
    start->online = boxask_line(rest, policy_online, &value);
    if (!start->online && !boxask_line(rest, policy_offline, &value)) return false;
    boxask_halves(value, &start->program, &start->image);
    return true;
}

static boxask_refusal take_scratch(boxask_start *start, core_str_t *rest) {
    core_str_t value;
    core_str_t bytes;
    if (!boxask_line(rest, policy_scratch, &value)) return BOXASK_FINE;
    boxask_halves(value, &bytes, &start->scratch);
    if (!boxask_number_read(bytes, &start->scratch_bytes)) return BOXASK_NO_FORM;
    if (start->scratch_bytes == 0u || start->scratch_bytes > INT64_MAX) return BOXASK_BAD_NUMBER;
    if (!boxask_is_path(start->scratch)) return BOXASK_BAD_PATH;
    return boxask_is_reserved(start->scratch) ? BOXASK_RESERVED_PLACE : BOXASK_FINE;
}

static boxask_refusal add_start(boxask_policy *policy, const boxask_start *start) {
    if (policy->start_count == BOXASK_STARTS) return BOXASK_TOO_MANY;
    if (!boxask_is_program(start->program)) return BOXASK_BAD_WORD;
    if (!boxask_is_image(start->image)) return BOXASK_BAD_IMAGE;
    for (uint32_t index = 0; index < policy->start_count; index++) {
        const boxask_start *earlier = &policy->starts[index];
        if (core_str_eq(earlier->program, start->program) && core_str_eq(earlier->image, start->image)) return BOXASK_TWICE;
    }
    policy->starts[policy->start_count] = *start;
    policy->start_count++;
    return BOXASK_FINE;
}

static boxask_refusal take_starts(boxask_policy *policy, core_str_t *rest) {
    boxask_refusal refusal = BOXASK_FINE;
    boxask_start start;
    while (refusal == BOXASK_FINE && take_start(rest, &start)) {
        refusal = take_scratch(&start, rest);
        refusal = refusal == BOXASK_FINE ? add_start(policy, &start) : refusal;
    }
    return refusal;
}

static boxask_refusal take_top(boxask_policy *policy, core_str_t *rest) {
    if (!boxask_line_is(rest, policy_head) || !boxask_line(rest, policy_client, &policy->client)) return BOXASK_NO_FORM;
    if (!boxask_is_path(policy->client)) return BOXASK_BAD_PATH;
    if (!boxask_numbers_read(rest, policy->numbers)) return BOXASK_NO_FORM;
    return boxask_numbers_hold(policy->numbers) ? BOXASK_FINE : BOXASK_BAD_NUMBER;
}

static boxask_refusal take_all(boxask_policy *policy, core_str_t rest) {
    boxask_refusal refusal = take_top(policy, &rest);
    refusal = refusal == BOXASK_FINE ? take_disks(policy, &rest) : refusal;
    refusal = refusal == BOXASK_FINE ? take_roots(policy, &rest) : refusal;
    refusal = refusal == BOXASK_FINE ? take_sockets(policy, &rest) : refusal;
    refusal = refusal == BOXASK_FINE ? take_starts(policy, &rest) : refusal;
    if (refusal != BOXASK_FINE) return refusal;
    return boxask_line_is(&rest, policy_end) && rest.len == 0u ? BOXASK_FINE : BOXASK_NO_FORM;
}

boxask_refusal boxask_policy_read(boxask_policy *policy, core_str_t text) {
    boxask_refusal refusal;
    memset(policy, 0, sizeof *policy);
    if (text.len > BOXASK_TEXT) return BOXASK_TOO_LONG;
    refusal = take_all(policy, text);
    if (refusal != BOXASK_FINE) memset(policy, 0, sizeof *policy);
    return refusal;
}
