#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/guard/guard.h"

static const core_str_t line_end = {"\n", 1};
const char guard_list_path[] = "tools/guard/files.tsv";

static const int32_t exits[] = {
    [GUARDFILES_ASK_NOBODY] = GUARD_NOBODY,
    [GUARDFILES_ASK_TWO_READERS] = GUARD_TWO_READERS,
    [GUARDFILES_ASK_OWNER] = GUARD_OWNER,
    [GUARDFILES_ASK_JUDGECHANGE] = GUARD_JUDGE_ALONE,
};

static void fetch(const guard_tree *tree, core_str_t path, guard_file *file) {
    file->size = 0;
    file->state = tree->read(tree->context, path, file);
}

static guardfiles_file shown(const guard_file *file) {
    if (file->state == GUARD_MISSING) return (guardfiles_file){.there = false};
    if (file->state != GUARD_PLAIN) return (guardfiles_file){.bytes = "", .size = 1, .there = true};
    return (guardfiles_file){.bytes = file->bytes, .size = file->size & UINT32_MAX, .there = true};
}

static guardfiles_answer judge(guard_work *work, const guardfiles_change *change, uint32_t count) {
    const guardfiles_input input = {
        .list_path = core_str_from_cstr(guard_list_path), .list = shown(&work->list), .changes = change, .change_count = count};
    guardfiles_answer answer;
    return guardfiles_judge(&work->space, &input, &answer);
}

static bool either(const guard_work *work, guard_state state) {
    return work->before.state == state || work->after.state == state;
}

static guard_why why_of(const guard_work *work, guardfiles_answer answer) {
    if (answer == GUARDFILES_LOOSER && work->after.state == GUARD_MISSING) return GUARD_WHY_GONE;
    if (answer != GUARDFILES_NOT_KNOWN) return GUARD_WHY_ANSWER;
    if (either(work, GUARD_NOT_PLAIN)) return GUARD_WHY_NOT_PLAIN;
    return either(work, GUARD_TOO_LARGE) ? GUARD_WHY_TOO_LARGE : GUARD_WHY_ANSWER;
}

static guard_fault look_at(guard_work *work, const guard_change *change, core_str_t path, guard_found *found) {
    guardfiles_change one = {.path = path};
    if (path.len > GUARD_PATH_BYTES) return GUARD_IN_NEITHER;
    fetch(&change->before, path, &work->before);
    fetch(&change->after, path, &work->after);
    if (either(work, GUARD_NOT_READ)) return GUARD_FILE_NOT_READ;
    if (work->before.state == GUARD_MISSING && work->after.state == GUARD_MISSING) return GUARD_IN_NEITHER;
    one.before = shown(&work->before);
    one.after = shown(&work->after);
    found->answer = judge(work, &one, 1);
    found->why = why_of(work, found->answer);
    return GUARD_NO_FAULT;
}

static guard_fault look_at_all(guard_work *work, const guard_change *change, guard_result *result) {
    const bool list_known = judge(work, NULL, 0) == GUARDFILES_NOT_PROTECTED;
    core_str_t rest = change->paths;
    core_str_t path;
    while (core_str_split_once(rest, line_end, &path, &rest)) {
        guard_found *found = &work->found[result->count];
        guard_fault fault;
        if (result->count == GUARD_PATHS) return GUARD_TOO_MANY_PATHS;
        result->count++;
        fault = look_at(work, change, path, found);
        if (fault != GUARD_NO_FAULT) return fault;
        if (!list_known) found->why = GUARD_WHY_NO_LIST;
        if (found->answer > result->worst) result->worst = found->answer;
    }
    return GUARD_NO_FAULT;
}

static guard_fault look(guard_work *work, const guard_change *change, guard_result *result) {
    if (change->paths.len == 0) return GUARD_NO_PATHS;
    if (change->paths.ptr[change->paths.len - 1] != '\n') return GUARD_PATHS_CUT;
    fetch(&change->before, core_str_from_cstr(guard_list_path), &work->list);
    if (work->list.state == GUARD_NOT_READ) return GUARD_LIST_NOT_READ;
    return look_at_all(work, change, result);
}

guard_result guard_look(guard_work *work, const guard_change *change) {
    guard_result result = {.exit = GUARD_NO_ANSWER, .worst = GUARDFILES_NOT_PROTECTED};
    result.fault = look(work, change, &result);
    if (result.fault == GUARD_NO_FAULT) result.exit = exits[guardfiles_asks(result.worst)];
    return result;
}
