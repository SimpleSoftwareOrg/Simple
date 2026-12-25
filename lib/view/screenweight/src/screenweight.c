#include "lib/view/screenweight/screenweight.h"

enum {
    WEIGHT_STEP = 4,
    WEIGHT_NUMBER = 8,
    WEIGHT_VALUE = 20,
    WEIGHT_PROGRAM = 12,
    WEIGHT_LIST = 13,
    WEIGHT_KEPT_PART = 15,
    WEIGHT_SENT_PART = 64,
    WEIGHT_SENT_SETTING = 72,
    WEIGHT_LINK = 4,
    WEIGHT_WRITE = 56,
    WEIGHT_WRITE_STEP = 8,
    WEIGHT_TEN = 10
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

static void weight_text(screenweight_bulk *bulk, core_str_t text) {
    bulk->texts++;
    bulk->bytes += ((uint64_t)text.len + WEIGHT_STEP - 1) / WEIGHT_STEP * WEIGHT_STEP;
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] == '$' || text.ptr[index] == '(' || text.ptr[index] == ':') bulk->pieces++;
    }
}

static void weight_key(screenweight_bulk *bulk, core_str_t key) {
    bulk->keys++;
    bulk->longest_key = key.len > bulk->longest_key ? key.len : bulk->longest_key;
    weight_text(bulk, key);
}

static uint64_t weight_whole(uint64_t bytes) {
    return (bytes + WEIGHT_WRITE_STEP - 1) / WEIGHT_WRITE_STEP * WEIGHT_WRITE_STEP;
}

static uint64_t weight_step(const weight_stop *stop) {
    uint64_t bytes = 2;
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
    bulk->written += WEIGHT_WRITE + weight_whole(path) + weight_whole(text.len);
    if (json_obj_get(value, core_str_from_cstr("@path")) != NULL) bulk->paths++;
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
        uint64_t below = stop->path + weight_step(stop);
        stop->next++;
        weight_enter(&walk, bulk, child, below);
    }
    return true;
}

bool screenweight_bulk_of(screenweight_bulk *bulk, const json_value_t *root) {
    return screenweight_bulk_under(bulk, root, 0);
}

static uint64_t weight_program(const screenweight_bulk *bulk, bool written) {
    uint64_t numbers = bulk->values + bulk->keys - bulk->texts;
    uint64_t steps = written ? 1 : bulk->values + bulk->keys + 2 * bulk->pieces - 2 * bulk->paths;
    return WEIGHT_PROGRAM + WEIGHT_VALUE * steps + WEIGHT_NUMBER * numbers + bulk->bytes;
}

static bool weight_names(core_str_t key) {
    return core_str_eq(key, core_str_from_cstr("id")) || core_str_eq(key, core_str_from_cstr("component")) ||
           core_str_eq(key, core_str_from_cstr("@catalogId"));
}

static bool weight_setting(screenweight *weight, core_str_t key, const json_value_t *value) {
    screenweight_bulk bulk;
    bool list = json_type(value) == JSON_ARRAY;
    if (!screenweight_bulk_of(&bulk, value)) return false;
    if (weight_names(key)) {
        weight->sent += bulk.bytes;
        return true;
    }
    uint64_t kept = weight_program(&bulk, !list && json_type(value) != JSON_OBJECT);
    if (list && core_str_eq(key, core_str_from_cstr("children"))) kept = WEIGHT_LIST + WEIGHT_LINK * (uint64_t)json_len(value);
    weight->kept += kept;
    weight->sent += WEIGHT_SENT_SETTING + key.len + kept;
    return true;
}

bool screenweight_add(screenweight *weight, const json_value_t *part) {
    weight->kept += WEIGHT_KEPT_PART;
    weight->sent += WEIGHT_SENT_PART;
    for (size_t index = 0; index < json_len(part); index++) {
        if (!weight_setting(weight, json_key_at(part, index), json_at(part, index))) return false;
    }
    return true;
}
