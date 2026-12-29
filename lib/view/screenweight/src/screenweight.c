#include "lib/view/screenweight/screenweight.h"

enum {
    WEIGHT_STEP = 4,
    WEIGHT_NUMBER = 8,
    WEIGHT_VALUE = 8,
    WEIGHT_PROGRAM = 8,
    WEIGHT_LIST = 13,
    WEIGHT_KEPT_PART = 15,
    WEIGHT_SENT_PART = 64,
    WEIGHT_SENT_SETTING = 72,
    WEIGHT_LINK = 4,
    WEIGHT_WRITE = 56,
    WEIGHT_WRITE_STEP = 8,
    WEIGHT_TEN = 10,
    WEIGHT_TEXTS = 16,
    WEIGHT_CALL = 4
};

typedef struct weight_stop {
    const json_value_t *value;
    size_t next;
    uint64_t path;
} weight_stop;

typedef struct weight_texts {
    core_str_t texts[WEIGHT_TEXTS];
    size_t count;
} weight_texts;

typedef struct weight_walk {
    weight_texts *seen;
    weight_stop stops[SCREENWEIGHT_DEPTH_MAX];
    size_t depth;
} weight_walk;

static bool weight_new(weight_texts *seen, core_str_t text) {
    if (seen == NULL) return true;
    for (size_t index = 0; index < seen->count; index++) {
        if (core_str_eq(seen->texts[index], text)) return false;
    }
    if (seen->count == WEIGHT_TEXTS) return true;
    seen->texts[seen->count] = text;
    seen->count++;
    return true;
}

static void weight_pieces(screenweight_bulk *bulk, core_str_t text) {
    uint32_t before = 0;
    for (size_t index = 0; index < text.len; index++) {
        uint32_t letter = (unsigned char)text.ptr[index];
        if (letter == '$' || letter == '(' || letter == ':') bulk->pieces++;
        if (before == ':' && (letter == '-' || (letter >= '0' && letter <= '9'))) bulk->numbers++;
        if (letter != ' ') before = letter;
    }
}

static void weight_text(weight_walk *walk, screenweight_bulk *bulk, core_str_t text) {
    bulk->texts++;
    weight_pieces(bulk, text);
    if (weight_new(walk->seen, text)) bulk->bytes += ((uint64_t)text.len + WEIGHT_STEP - 1) / WEIGHT_STEP * WEIGHT_STEP;
}

static void weight_key(weight_walk *walk, screenweight_bulk *bulk, core_str_t key) {
    bulk->keys++;
    bulk->longest_key = key.len > bulk->longest_key ? key.len : bulk->longest_key;
    weight_text(walk, bulk, key);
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
    if (json_get_str(value, &text)) weight_text(walk, bulk, text);
    if (json_type(value) == JSON_NUMBER) bulk->numbers++;
    bulk->written += WEIGHT_WRITE + weight_whole(path) + weight_whole(text.len);
    if (json_obj_get(value, core_str_from_cstr("@path")) != NULL) bulk->paths++;
    if (json_obj_get(value, core_str_from_cstr("@call")) != NULL && json_obj_get(value, core_str_from_cstr("args")) != NULL) bulk->calls++;
    if (json_type(value) != JSON_OBJECT && json_type(value) != JSON_ARRAY) return;
    walk->stops[walk->depth] = (weight_stop){.value = value, .path = path};
    walk->depth++;
}

static bool weight_bulk(screenweight_bulk *bulk, const json_value_t *root, uint64_t path, weight_texts *seen) {
    weight_walk walk = {.seen = seen, .depth = 0};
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
        if (json_type(stop->value) == JSON_OBJECT) weight_key(&walk, bulk, json_key_at(stop->value, stop->next));
        uint64_t below = stop->path + weight_step(stop);
        stop->next++;
        weight_enter(&walk, bulk, child, below);
    }
    return true;
}

bool screenweight_bulk_under(screenweight_bulk *bulk, const json_value_t *root, uint64_t path) {
    return weight_bulk(bulk, root, path, NULL);
}

bool screenweight_bulk_of(screenweight_bulk *bulk, const json_value_t *root) {
    return screenweight_bulk_under(bulk, root, 0);
}

static uint64_t weight_steps(const screenweight_bulk *bulk, bool written) {
    return written ? 1 : bulk->values + bulk->keys + 2 * bulk->pieces - 2 * bulk->paths - WEIGHT_CALL * bulk->calls;
}

static uint64_t weight_program(const screenweight_bulk *bulk, uint64_t steps) {
    return WEIGHT_PROGRAM + WEIGHT_VALUE * steps + WEIGHT_NUMBER * bulk->numbers + bulk->bytes;
}

static bool weight_names(core_str_t key) {
    return core_str_eq(key, core_str_from_cstr("id")) || core_str_eq(key, core_str_from_cstr("component")) ||
           core_str_eq(key, core_str_from_cstr("@catalogId"));
}

static bool weight_setting(screenweight *weight, core_str_t key, const json_value_t *value) {
    screenweight_bulk bulk;
    weight_texts seen = {.count = 0};
    bool list = json_type(value) == JSON_ARRAY;
    if (!weight_bulk(&bulk, value, 0, &seen)) return false;
    if (weight_names(key)) {
        weight->sent += bulk.bytes;
        return true;
    }
    uint64_t steps = weight_steps(&bulk, !list && json_type(value) != JSON_OBJECT);
    uint64_t kept = weight_program(&bulk, steps);
    if (steps > SCREENWEIGHT_STEPS_MAX) return false;
    if (list && core_str_eq(key, core_str_from_cstr("children"))) kept = WEIGHT_LIST + WEIGHT_LINK * (uint64_t)json_len(value);
    weight->kept += kept;
    weight->sent += WEIGHT_SENT_SETTING + key.len + kept;
    return true;
}

bool screenweight_add(screenweight *weight, const json_value_t *part) {
    uint64_t before = weight->kept;
    weight->kept += WEIGHT_KEPT_PART;
    weight->sent += WEIGHT_SENT_PART;
    for (size_t index = 0; index < json_len(part); index++) {
        if (!weight_setting(weight, json_key_at(part, index), json_at(part, index))) return false;
    }
    return weight->kept - before <= SCREENWEIGHT_PART_MAX;
}
