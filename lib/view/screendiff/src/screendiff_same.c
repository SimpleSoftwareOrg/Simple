#include "lib/view/screendiff/src/screendiff_internal.h"

enum { SAME_STEPS = JSON_MAX_DEPTH + 2 };

typedef struct same_step {
    diff_pair pair;
    size_t next;
} same_step;

core_str_t diff_string(const json_value_t *value) {
    core_str_t text = {0};
    return json_get_str(value, &text) ? text : (core_str_t){0};
}

static core_str_t same_number(const json_value_t *value) {
    core_str_t text = {0};
    return json_number_text(value, &text) ? text : (core_str_t){0};
}

static bool same_flag(const json_value_t *value) {
    bool flag = false;
    return json_get_bool(value, &flag) && flag;
}

static bool same_here(const diff_pair *pair) {
    json_type_t type = json_type(pair->before);
    if (type != json_type(pair->after)) return false;
    if (type == JSON_STRING) return core_str_eq(diff_string(pair->before), diff_string(pair->after));
    if (type == JSON_NUMBER) return core_str_eq(same_number(pair->before), same_number(pair->after));
    if (type == JSON_BOOL) return same_flag(pair->before) == same_flag(pair->after);
    return json_len(pair->before) == json_len(pair->after);
}

static diff_pair same_inside(const same_step *step) {
    diff_pair inside = {.before = json_at(step->pair.before, step->next), .after = json_at(step->pair.after, step->next)};
    if (json_type(step->pair.before) == JSON_OBJECT) inside.after = json_obj_get(step->pair.after, json_key_at(step->pair.before, step->next));
    return inside;
}

static bool same_walk(same_step *steps, const diff_pair *pair) {
    uint32_t depth = 1;
    if (!same_here(pair)) return false;
    steps[0] = (same_step){.pair = *pair};
    while (depth > 0) {
        same_step *step = &steps[depth - 1];
        if (step->next == json_len(step->pair.before)) {
            depth--;
            continue;
        }
        const diff_pair inside = same_inside(step);
        step->next++;
        if (depth > JSON_MAX_DEPTH || !same_here(&inside)) return false;
        steps[depth] = (same_step){.pair = inside};
        depth++;
    }
    return true;
}

bool diff_empty(const json_value_t *value) {
    json_type_t type = json_type(value);
    if (type == JSON_BOOL) return !same_flag(value);
    if (type == JSON_STRING) return diff_string(value).len == 0;
    return type != JSON_NUMBER && json_len(value) == 0;
}

bool diff_same(diff_work *work, const diff_pair *pair) {
    if (diff_empty(pair->before) && diff_empty(pair->after)) return true;
    size_t mark = core_arena_mark(work->arena);
    same_step *steps = core_arena_alloc(work->arena, sizeof(same_step) * SAME_STEPS, _Alignof(same_step));
    bool same = steps != NULL && same_walk(steps, pair);
    return core_arena_reset_to(work->arena, mark) && same;
}

const json_value_t *diff_get(const json_value_t *object, const char *key) {
    return json_obj_get(object, core_str_from_cstr(key));
}

diff_pair diff_member(const diff_pair *pair, const char *key) {
    return (diff_pair){.before = diff_get(pair->before, key), .after = diff_get(pair->after, key)};
}

core_str_t diff_text(const json_value_t *object, const char *key) {
    return diff_string(diff_get(object, key));
}

const json_value_t *diff_named(const json_value_t *list, const char *key, core_str_t name) {
    for (size_t index = 0; index < json_len(list); index++) {
        if (core_str_eq(diff_text(json_at(list, index), key), name)) return json_at(list, index);
    }
    return NULL;
}

bool diff_listed(const char *list, core_str_t wanted) {
    core_str_t rest = core_str_from_cstr(list);
    core_str_t one = {0};
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(" "), &one, &rest);
        if (core_str_eq(one, wanted)) return true;
    }
    return false;
}
