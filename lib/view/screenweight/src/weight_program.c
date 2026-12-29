#include "lib/view/screenweight/src/weight_program.h"

#include "lib/view/screenweight/screenweight.h"

enum { WEIGHT_CALL_LEVELS = 2, WEIGHT_PAIR = 2, WEIGHT_CALL_OPEN = 3, WEIGHT_CALL_READ = 9, WEIGHT_PATH_READ = 5 };

typedef enum weight_kind { WEIGHT_PLAIN = 0, WEIGHT_CALL, WEIGHT_FORMAT } weight_kind;

typedef struct weight_stop {
    const json_value_t *value;
    uint32_t next;
    uint32_t level;
    weight_kind kind;
} weight_stop;

typedef struct weight_walk {
    weight_program *program;
    weight_stop stops[SCREENWEIGHT_DEPTH_MAX];
    uint32_t depth;
    uint32_t level;
} weight_walk;

void weight_step(weight_program *program) {
    program->steps++;
    program->held++;
    if (program->held > program->most) program->most = program->held;
    if (program->steps + program->open > program->top) program->top = program->steps + program->open;
}

void weight_keep(weight_program *program, core_str_t text) {
    for (uint32_t index = 0; index < program->count; index++) {
        if (core_str_eq(program->texts[index], text)) return;
    }
    program->bytes += text.len;
    if (program->count == WEIGHT_TEXTS) return;
    program->texts[program->count] = text;
    program->count++;
}

void weight_say(weight_program *program, core_str_t text) {
    weight_step(program);
    weight_keep(program, text);
}

void weight_number(weight_program *program) {
    weight_step(program);
    program->bytes += WEIGHT_NUMBER;
    program->read += WEIGHT_NUMBER;
}

void weight_call_end(weight_program *program, uint32_t held) {
    weight_step(program);
    program->held = held;
    weight_step(program);
}

void weight_call_name(weight_program *program, core_str_t name) {
    if (core_str_starts_with(name, core_str_from_cstr("@"))) {
        program->bytes += WEIGHT_NUMBER;
        return;
    }
    weight_keep(program, name);
}

uint64_t weight_program_bytes(const weight_program *program) {
    return WEIGHT_PROGRAM_HEAD + WEIGHT_PROGRAM_STEP * (uint64_t)program->steps + program->bytes;
}

static bool weight_open(weight_walk *walk, const json_value_t *value, weight_kind kind) {
    walk->level += kind == WEIGHT_PLAIN ? 1 : WEIGHT_CALL_LEVELS;
    if (walk->level >= SCREENWEIGHT_DEPTH_MAX) return false;
    walk->stops[walk->depth] = (weight_stop){.value = value, .level = walk->level, .kind = kind};
    walk->depth++;
    return true;
}

static bool weight_call(weight_walk *walk, const json_value_t *value, core_str_t name) {
    bool format = core_str_eq(name, core_str_from_cstr("formatString"));
    weight_call_name(walk->program, name);
    walk->program->read += WEIGHT_CALL_READ + name.len;
    walk->program->open += WEIGHT_CALL_OPEN;
    return weight_open(walk, json_obj_get(value, core_str_from_cstr("args")), format ? WEIGHT_FORMAT : WEIGHT_CALL);
}

static bool weight_object(weight_walk *walk, const json_value_t *value) {
    core_str_t text = {0};
    if (json_get_str(json_obj_get(value, core_str_from_cstr("@path")), &text)) {
        walk->program->open++;
        walk->program->read += WEIGHT_PATH_READ + text.len;
        weight_say(walk->program, text);
        walk->program->open--;
        return true;
    }
    if (json_get_str(json_obj_get(value, core_str_from_cstr("@call")), &text)) return weight_call(walk, value, text);
    return weight_open(walk, value, WEIGHT_PLAIN);
}

static bool weight_enter(weight_walk *walk, const json_value_t *value, bool format) {
    core_str_t text = {0};
    json_type_t type = json_type(value);
    if (type == JSON_OBJECT || type == JSON_ARRAY) return weight_object(walk, value);
    if (json_get_str(value, &text)) {
        walk->program->read += text.len;
        if (format) return weight_template(walk->program, text);
        weight_say(walk->program, text);
        return true;
    }
    if (type == JSON_NUMBER) weight_number(walk->program);
    else weight_step(walk->program);
    return true;
}

static void weight_close(weight_walk *walk) {
    const weight_stop *stop = &walk->stops[walk->depth - 1];
    walk->depth--;
    if (stop->kind == WEIGHT_PLAIN) {
        weight_step(walk->program);
        return;
    }
    walk->program->open -= WEIGHT_CALL_OPEN;
    weight_call_end(walk->program, walk->program->held - WEIGHT_PAIR * stop->next);
}

static bool weight_next(weight_walk *walk) {
    weight_stop *stop = &walk->stops[walk->depth - 1];
    const json_value_t *child = json_at(stop->value, stop->next);
    bool format = false;
    if (json_type(stop->value) == JSON_OBJECT) {
        core_str_t key = json_key_at(stop->value, stop->next);
        walk->program->read += key.len;
        weight_say(walk->program, key);
        format = stop->kind == WEIGHT_FORMAT && core_str_eq(key, core_str_from_cstr("value"));
    }
    stop->next++;
    walk->level = stop->level;
    return weight_enter(walk, child, format);
}

bool weight_value(weight_program *program, const json_value_t *root) {
    weight_walk walk = {.program = program, .depth = 0};
    if (!weight_enter(&walk, root, false)) return false;
    while (walk.depth > 0) {
        const weight_stop *stop = &walk.stops[walk.depth - 1];
        if (stop->next == json_len(stop->value)) weight_close(&walk);
        else if (!weight_next(&walk)) return false;
    }
    return program->top <= SCREENWEIGHT_STEPS_MAX && program->most <= SCREENWEIGHT_VALUES_MAX && program->read <= SCREENWEIGHT_PART_MAX;
}
