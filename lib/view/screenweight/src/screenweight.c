#include "lib/view/screenweight/screenweight.h"

#include "lib/view/screenweight/src/weight_program.h"

enum {
    WEIGHT_STEP = 4,
    WEIGHT_WRITE = 56,
    WEIGHT_WRITE_STEP = 8,
    WEIGHT_TEN = 10,
    WEIGHT_INDEX_LEAST = sizeof "/0" - 1,
    WEIGHT_WORD = 4,
    WEIGHT_PART = 4,
    WEIGHT_PART_HEAD = 8,
    WEIGHT_LIST = 13,
    WEIGHT_TEMPLATE = 9,
    WEIGHT_PLAIN_HEAD = 16,
    WEIGHT_PLAIN_LEAST = 8,
    WEIGHT_SPOKEN = 16,
    WEIGHT_SPOKEN_HEAD = 16,
    WEIGHT_SPOKEN_LEAST = 9,
    WEIGHT_SPOKEN_KEY = 15,
    WEIGHT_SENT_PART = 56,
    WEIGHT_SENT_SETTING = 64
};

typedef struct weight_stop {
    const json_value_t *value;
    size_t next;
    uint64_t path;
} weight_stop;

typedef struct weight_walk {
    weight_stop stops[SCREENWEIGHT_DEPTH_MAX];
    size_t depth;
} weight_walk;

static uint64_t weight_rounded(uint64_t bytes, uint64_t step) {
    return (bytes + step - 1) / step * step;
}

static void weight_text(screenweight_bulk *bulk, core_str_t text) {
    bulk->texts++;
    bulk->bytes += weight_rounded(text.len, WEIGHT_STEP);
}

static void weight_key(screenweight_bulk *bulk, core_str_t key) {
    bulk->longest_key = key.len > bulk->longest_key ? key.len : bulk->longest_key;
    weight_text(bulk, key);
}

static uint64_t weight_below(const weight_stop *stop) {
    uint64_t bytes = WEIGHT_INDEX_LEAST;
    if (json_type(stop->value) == JSON_OBJECT) {
        core_str_t key = json_key_at(stop->value, stop->next);
        bytes = 1 + (uint64_t)key.len;
        for (size_t index = 0; index < key.len; index++) {
            if (key.ptr[index] == '/' || key.ptr[index] == '~') bytes++;
        }
        return bytes;
    }
    for (size_t left = stop->next / WEIGHT_TEN; left > 0; left /= WEIGHT_TEN) bytes++;
    return bytes;
}

static void weight_enter(weight_walk *walk, screenweight_bulk *bulk, const json_value_t *value, uint64_t path) {
    core_str_t text = {0};
    bulk->values++;
    if (json_get_str(value, &text)) weight_text(bulk, text);
    bulk->written += WEIGHT_WRITE + weight_rounded(path, WEIGHT_WRITE_STEP) + weight_rounded(text.len, WEIGHT_WRITE_STEP);
    if (json_type(value) != JSON_OBJECT && json_type(value) != JSON_ARRAY) return;
    walk->stops[walk->depth] = (weight_stop){.value = value, .path = path};
    walk->depth++;
}

bool screenweight_bulk_under(screenweight_bulk *bulk, const json_value_t *root, uint64_t path) {
    weight_walk walk = {.depth = 0};
    *bulk = (screenweight_bulk){0};
    weight_enter(&walk, bulk, root, path);
    while (walk.depth > 0) {
        weight_stop *stop = &walk.stops[walk.depth - 1];
        if (stop->next == json_len(stop->value)) {
            walk.depth--;
            continue;
        }
        if (walk.depth == SCREENWEIGHT_DEPTH_MAX) return false;
        const json_value_t *child = json_at(stop->value, stop->next);
        if (json_type(stop->value) == JSON_OBJECT) weight_key(bulk, json_key_at(stop->value, stop->next));
        uint64_t below = stop->path + weight_below(stop);
        stop->next++;
        weight_enter(&walk, bulk, child, below);
    }
    return true;
}

bool screenweight_bulk_of(screenweight_bulk *bulk, const json_value_t *root) {
    return screenweight_bulk_under(bulk, root, 0);
}

static bool weight_is(core_str_t key, const char *name) {
    return core_str_eq(key, core_str_from_cstr(name));
}

static uint64_t weight_larger(uint64_t bytes, uint64_t least) {
    return bytes > least ? bytes : least;
}

static void weight_put(screenweight *weight, uint64_t kept, uint64_t sent) {
    weight->kept += kept;
    weight->sent += WEIGHT_SENT_SETTING + weight_rounded(sent, WEIGHT_WRITE_STEP);
}

static bool weight_bound(uint64_t *bytes, const json_value_t *value) {
    weight_program program = {.count = 0};
    bool good = weight_value(&program, value);
    *bytes = weight_program_bytes(&program);
    return good;
}

static bool weight_holds(const json_value_t *value) {
    return json_type(value) == JSON_OBJECT || json_type(value) == JSON_ARRAY;
}

static bool weight_attribute(screenweight *weight, core_str_t key, const json_value_t *value) {
    uint64_t bytes = 0;
    uint64_t name = weight_rounded(WEIGHT_SPOKEN_KEY + key.len, WEIGHT_WRITE_STEP);
    core_str_t text = {0};
    if (weight_holds(value)) {
        if (!weight_bound(&bytes, value)) return false;
        weight_put(weight, key.len + bytes, name + bytes - WEIGHT_WORD);
        return true;
    }
    if (json_get_str(value, &text)) bytes = weight_larger(text.len, WEIGHT_SPOKEN_LEAST);
    weight_put(weight, WEIGHT_SPOKEN_HEAD + key.len + bytes, name + text.len);
    return true;
}

static bool weight_spoken(screenweight *weight, const json_value_t *value) {
    weight->kept += WEIGHT_SPOKEN;
    for (size_t index = 0; index < json_len(value); index++) {
        if (!weight_attribute(weight, json_key_at(value, index), json_at(value, index))) return false;
    }
    return true;
}

static bool weight_names(const json_value_t *list) {
    core_str_t text = {0};
    for (size_t index = 0; index < json_len(list); index++) {
        if (!json_get_str(json_at(list, index), &text)) return false;
    }
    return json_type(list) == JSON_ARRAY;
}

static bool weight_children(screenweight *weight, core_str_t key, const json_value_t *value) {
    bool list = weight_is(key, "children");
    core_str_t text = {0};
    uint64_t name = weight_rounded(key.len, WEIGHT_WRITE_STEP);
    if (list && json_get_str(json_obj_get(value, core_str_from_cstr("path")), &text)) {
        weight_put(weight, WEIGHT_TEMPLATE + text.len, name + text.len);
        return true;
    }
    bool one = json_get_str(value, &text) && (list || weight_is(key, "child"));
    if (!one && !(list && weight_names(value))) return false;
    uint64_t links = WEIGHT_WORD * (one ? 1 : (uint64_t)json_len(value));
    weight_put(weight, WEIGHT_LIST + links, name + links);
    return true;
}

static const json_value_t *weight_inner(core_str_t key, const json_value_t *value) {
    const json_value_t *event = json_obj_get(value, core_str_from_cstr("event"));
    bool plain = json_type(event) == JSON_OBJECT && json_obj_get(event, core_str_from_cstr("@path")) == NULL &&
                 json_obj_get(event, core_str_from_cstr("@call")) == NULL;
    return weight_is(key, "action") && plain && json_len(value) == 1 ? event : value;
}

static bool weight_setting(screenweight *weight, core_str_t key, const json_value_t *value) {
    core_str_t text = {0};
    uint64_t bytes = 0;
    uint64_t name = weight_rounded(key.len, WEIGHT_WRITE_STEP);
    if (weight_children(weight, key, value)) return true;
    if (weight_holds(value)) {
        if (!weight_bound(&bytes, weight_inner(key, value))) return false;
        weight_put(weight, bytes, name + bytes - WEIGHT_WORD);
        return true;
    }
    if (json_get_str(value, &text) || json_type(value) == JSON_NUMBER) bytes = weight_larger(text.len, WEIGHT_PLAIN_LEAST);
    weight_put(weight, WEIGHT_PLAIN_HEAD + bytes, name + text.len);
    return true;
}

static bool weight_member(screenweight *weight, core_str_t key, const json_value_t *value) {
    core_str_t text = {0};
    if (weight_is(key, "id") || weight_is(key, "component") || weight_is(key, "@catalogId")) {
        if (json_get_str(value, &text)) weight->sent += weight_rounded(text.len, WEIGHT_WRITE_STEP);
        return true;
    }
    if (weight_is(key, "@accessibility") && json_type(value) == JSON_OBJECT) return weight_spoken(weight, value);
    return weight_setting(weight, key, value);
}

bool screenweight_add(screenweight *weight, const json_value_t *part) {
    screenweight own = {.kept = WEIGHT_PART, .sent = WEIGHT_SENT_PART};
    for (size_t index = 0; index < json_len(part); index++) {
        if (!weight_member(&own, json_key_at(part, index), json_at(part, index))) return false;
    }
    own.kept = WEIGHT_PART_HEAD + weight_rounded(own.kept, WEIGHT_WORD);
    weight->kept += own.kept;
    weight->sent += own.sent;
    return own.kept <= SCREENWEIGHT_PART_MAX;
}
