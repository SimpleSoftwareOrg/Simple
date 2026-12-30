#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"

enum { OP_DASHES = 1, OP_REF = 2 };
enum { FOLDER_AND_VALUE = 2, THIS_FOLDER = sizeof "./" - 1 };

static size_t place_length(core_str_t place) {
    size_t length = place.len;
    while (length > 0 && place.ptr[length - 1u] == '/') length--;
    return length;
}

static bool is_place_word(core_str_t place, core_str_t word) {
    size_t length = place_length(place);
    if (length == 0) return false;
    if (word.len == length && memcmp(word.ptr, place.ptr, length) == 0) return true;
    return word.len == length + 1u && word.ptr[length] == '/' && memcmp(word.ptr, place.ptr, length) == 0;
}

bool shgit_is_buck(core_str_t word) {
    core_str_t tail = core_str_from_cstr("/buck2");
    if (word.len < tail.len) return false;
    return core_str_eq((core_str_t){word.ptr + word.len - tail.len, tail.len}, tail);
}

static bool skip_flag(const shgit_call *call, size_t *index) {
    core_str_t word = call->words[*index];
    if (shgit_is(word, "--no-pager") || shgit_is(word, "-P")) {
        (*index)++;
        return true;
    }
    if (!shgit_is(word, "-C") || *index + 1u >= call->count) return false;
    if (!shgit_is(call->words[*index + 1u], ".") && !is_place_word(call->place, call->words[*index + 1u])) return false;
    *index += FOLDER_AND_VALUE;
    return true;
}

size_t shgit_skip_head(const shgit_call *call) {
    size_t index = 1u;
    while (index < call->count && shgit_begins(call->words[index], '-')) {
        if (!skip_flag(call, &index)) return call->count;
    }
    return index;
}

const char *shgit_verb_name(const shgit_run *run) {
    size_t index = shgit_skip_head(&run->call);
    if (run->ask.verb == SHGIT_STATUS) return "git status";
    if (run->ask.verb == SHGIT_DIFF) return "git diff";
    if (index < run->call.count && shgit_is(run->call.words[index], "checkout")) return "git checkout";
    return "git restore";
}

static bool bad_path_byte(core_str_t path) {
    if (path.ptr[0] == ':') return true;
    for (size_t index = 0; index < path.len; index++) {
        char byte = path.ptr[index];
        if (byte == '*' || byte == '?' || byte == '[' || byte == '\\') return true;
    }
    return false;
}

static core_str_t strip_place(core_str_t place, core_str_t word) {
    size_t length = place_length(place);
    if (length == 0) return word;
    if (word.len == length && memcmp(word.ptr, place.ptr, length) == 0) return (core_str_t){word.ptr + length, 0};
    if (word.len > length && word.ptr[length] == '/' && memcmp(word.ptr, place.ptr, length) == 0) {
        return shgit_behind(word, length + 1u);
    }
    return word;
}

bool shgit_path(const shgit_run *run, core_str_t word, core_str_t *out) {
    if (word.len == 0) return false;
    core_str_t path = strip_place(run->call.place, word);
    while (core_str_starts_with(path, core_str_from_cstr("./"))) path = shgit_behind(path, THIS_FOLDER);
    if (path.len == 0 || shgit_is(path, ".")) {
        *out = (core_str_t){path.ptr, 0};
        return true;
    }
    if (path.ptr[path.len - 1u] == '/') path.len--;
    if (path.len == 0 || bad_path_byte(path) || !treerows_path_ok(path)) return false;
    *out = path;
    return true;
}

static bool diff_look(shgit_run *run, core_str_t word) {
    shgit_look look = SHGIT_WHOLE;
    if (shgit_is(word, "--stat")) look = SHGIT_STAT;
    else if (shgit_is(word, "--name-only")) look = SHGIT_NAMES;
    else if (shgit_is(word, "--name-status")) look = SHGIT_LETTERS;
    else return false;
    if (run->ask.looked) return false;
    run->ask.look = look;
    run->ask.looked = true;
    return true;
}

static bool diff_option(shgit_run *run, core_str_t word) {
    if (shgit_is(word, "--cached") || shgit_is(word, "--staged") || shgit_is(word, "--no-color")) return true;
    return diff_look(run, word);
}

static bool parse_diff_ref(shgit_run *run, core_str_t word, bool *saw_ref) {
    if (*saw_ref) return false;
    *saw_ref = true;
    if (shgit_is(word, "HEAD")) return true;
    if (run->call.latest == NULL) return false;
    run->ask.base = run->call.latest;
    return true;
}

static bool parse_diff_word(shgit_run *run, core_str_t word, bool *saw_ref, bool *saw_path) {
    core_str_t path;
    if (shgit_is(word, "--")) {
        run->ask.plain = true;
        return true;
    }
    if (shgit_begins(word, '-')) return diff_option(run, word);
    if (!*saw_path && (shgit_is(word, "HEAD") || shgit_is(word, "latest"))) {
        return parse_diff_ref(run, word, saw_ref);
    }
    *saw_path = true;
    return shgit_path(run, word, &path);
}

static bool parse_diff(shgit_run *run, size_t start) {
    bool saw_ref = false;
    bool saw_path = false;
    run->ask.verb = SHGIT_DIFF;
    run->ask.base = run->call.version;
    run->ask.first = start;
    for (size_t index = start; index < run->call.count; index++) {
        core_str_t word = run->call.words[index];
        core_str_t path;
        if (run->ask.plain) {
            if (!shgit_path(run, word, &path)) return false;
            continue;
        }
        if (!parse_diff_word(run, word, &saw_ref, &saw_path)) return false;
    }
    return true;
}

static bool parse_status(shgit_run *run, size_t start) {
    run->ask.verb = SHGIT_STATUS;
    run->ask.base = run->call.version;
    run->ask.first = start;
    for (size_t index = start; index < run->call.count; index++) {
        core_str_t word = run->call.words[index];
        core_str_t path;
        if (!run->ask.plain && shgit_is(word, "--")) {
            run->ask.plain = true;
            continue;
        }
        if (!run->ask.plain && shgit_begins(word, '-')) {
            if (!shgit_is(word, "-s") && !shgit_is(word, "--short") && !shgit_is(word, "--porcelain")) return false;
            run->ask.look = SHGIT_LETTERS;
            continue;
        }
        if (!shgit_path(run, word, &path)) return false;
    }
    return true;
}

static bool parse_back_paths(shgit_run *run, size_t start) {
    if (start >= run->call.count) return false;
    run->ask.verb = SHGIT_BACK;
    run->ask.base = run->call.version;
    run->ask.first = start;
    for (size_t index = start; index < run->call.count; index++) {
        core_str_t word = run->call.words[index];
        core_str_t path;
        if (!run->ask.plain && shgit_begins(word, '-')) return false;
        if (!shgit_path(run, word, &path)) return false;
    }
    run->ask.plain = true;
    return true;
}

static bool parse_back(shgit_run *run, core_str_t verb, size_t start) {
    if (shgit_is(verb, "checkout")) {
        if (start < run->call.count && shgit_is(run->call.words[start], "HEAD")) start++;
        if (start >= run->call.count || !shgit_is(run->call.words[start], "--")) return false;
        run->ask.plain = true;
        return parse_back_paths(run, start + 1u);
    }
    if (start < run->call.count && shgit_is(run->call.words[start], "--")) {
        run->ask.plain = true;
        return parse_back_paths(run, start + 1u);
    }
    return parse_back_paths(run, start);
}

static bool parse_git_tail(shgit_run *run, core_str_t verb, size_t start) {
    if (shgit_is(verb, "status")) return parse_status(run, start);
    if (shgit_is(verb, "diff")) return parse_diff(run, start);
    if (shgit_is(verb, "restore") || shgit_is(verb, "checkout")) return parse_back(run, verb, start);
    if (shgit_say_find(core_str_from_cstr("git"), verb) == NULL) return false;
    run->ask.verb = SHGIT_SAY;
    return true;
}

static bool parse_git(shgit_run *run) {
    size_t index = shgit_skip_head(&run->call);
    core_str_t verb;
    if (index >= run->call.count) return false;
    verb = run->call.words[index];
    if (shgit_is(verb, "checkout") && index + 1u < run->call.count && shgit_is(run->call.words[index + 1u], "-b")) {
        run->ask.verb = SHGIT_SAY;
        return true;
    }
    return parse_git_tail(run, verb, index + 1u);
}

static bool call_ok(const shgit_call *call) {
    if (call->count == 0 || call->count > SHGIT_WORDS) return false;
    return call->work != NULL && call->version != NULL && call->memory != NULL;
}

bool shgit_parse(shgit_run *run) {
    const shgit_call *call = &run->call;
    core_str_t word;
    if (!call_ok(call)) return false;
    word = call->words[0];
    if (shgit_is(word, "git")) return parse_git(run);
    if (shgit_is(word, "gh")) {
        if (call->count < SHGIT_WORDS_WITH_COMMAND || shgit_say_find(word, call->words[1]) == NULL) return false;
        run->ask.verb = SHGIT_SAY;
        return true;
    }
    if (shgit_say_find(word, core_str_from_cstr("")) == NULL) return false;
    run->ask.verb = SHGIT_SAY;
    return true;
}

static bool is_operand_skip(const shgit_run *run, core_str_t word, uint32_t *flags) {
    if (shgit_begins(word, '-')) return true;
    if (run->ask.verb == SHGIT_DIFF && (*flags & OP_REF) == 0 && (shgit_is(word, "HEAD") || shgit_is(word, "latest"))) {
        *flags |= OP_REF;
        return true;
    }
    return false;
}

bool shgit_next_operand(const shgit_run *run, size_t *index, core_str_t *out, uint32_t *flags) {
    while (*index < run->call.count) {
        core_str_t word = run->call.words[*index];
        (*index)++;
        if (run->ask.verb == SHGIT_BACK) return shgit_path(run, word, out);
        if ((*flags & OP_DASHES) == 0 && shgit_is(word, "--")) {
            *flags |= OP_DASHES;
            continue;
        }
        if ((*flags & OP_DASHES) == 0 && is_operand_skip(run, word, flags)) continue;
        *flags |= OP_REF;
        return shgit_path(run, word, out);
    }
    return false;
}

static bool path_covers(core_str_t filter, core_str_t path) {
    if (filter.len == 0 || core_str_eq(filter, path)) return true;
    return path.len > filter.len && path.ptr[filter.len] == '/' && core_str_starts_with(path, filter);
}

bool shgit_wanted(const shgit_run *run, core_str_t path) {
    size_t index = run->ask.first;
    uint32_t flags = run->ask.verb == SHGIT_BACK ? OP_DASHES : 0;
    bool any = false;
    core_str_t filter;
    while (shgit_next_operand(run, &index, &filter, &flags)) {
        any = true;
        if (path_covers(filter, path)) return true;
    }
    return !any;
}

static void check_diff_path(shgit_run *run, core_str_t path, bool after_dashes) {
    treerows_entry entry = {0};
    if (path.len == 0 || after_dashes) return;
    if (run->call.work->find(run->call.work->context, path, &entry)) return;
    if (run->ask.base->find(run->ask.base->context, path, &entry)) return;
    run->not_ours = true;
}

static void advance_walk_stage(shgit_run *run) {
    memset(&run->walk, 0, sizeof run->walk);
    run->in_body = false;
    run->second = false;
    run->stage = run->ask.verb == SHGIT_BACK ? SHGIT_WALK_BASE : SHGIT_WALK_WORK;
}

void shgit_check_step(shgit_run *run) {
    core_str_t path;
    uint32_t flags = (run->in_body ? OP_DASHES : 0u) | (run->second ? OP_REF : 0u);
    if (run->ask.verb == SHGIT_SAY) {
        shgit_say_step(run);
        return;
    }
    if (run->at == 0) run->at = run->ask.first;
    if (!shgit_next_operand(run, &run->at, &path, &flags)) {
        advance_walk_stage(run);
        return;
    }
    run->in_body = (flags & OP_DASHES) != 0;
    run->second = (flags & OP_REF) != 0;
    if (run->ask.verb == SHGIT_BACK) shgit_back_check(run, path);
    else check_diff_path(run, path, run->in_body);
}
