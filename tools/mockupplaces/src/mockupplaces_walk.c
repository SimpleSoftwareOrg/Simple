#include <string.h>

#include "tools/mockupplaces/src/mockupplaces_internal.h"

static const char walk_unknown[] = "has no type the program knows";
static const char walk_name[] = "has a name the table cannot hold";

bool mockupplaces_put(mockupplaces_job *job, const mockupplaces_step *step, mockupplaces_kind kind) {
    mockupplaces_row *row = job->rows;
    core_str_t place = core_str_from_cstr(step->place);
    for (uint32_t index = 0; index < job->row_count; index++, row++) {
        if (strcmp(row->place, step->place) != 0) continue;
        if (row->kind == kind) return true;
        if (row->kind < MOCKUPPLACES_BOUND || kind < MOCKUPPLACES_BOUND) {
            return mockupplaces_fail(job, place, "can hold two kinds that the table cannot tell apart");
        }
        row->kind = MOCKUPPLACES_BOUND;
        return true;
    }
    if (job->row_count == MOCKUPPLACES_ROWS) return mockupplaces_fail(job, place, "is one place too many");
    memcpy(row->place, step->place, sizeof row->place);
    row->kind = kind;
    job->row_count++;
    return true;
}

bool mockupplaces_push(mockupplaces_job *job, const mockupplaces_step *from, const json_value_t *schema) {
    if (job->waiting == MOCKUPPLACES_STACK) return mockupplaces_fail(job, core_str_from_cstr(from->place), "has too many parts");
    mockupplaces_step *next = &job->stack[job->waiting];
    *next = *from;
    next->schema = schema;
    next->depth = from->depth + 1;
    job->waiting++;
    return true;
}

static bool walk_extend(mockupplaces_step *step, const char *between, core_str_t name) {
    core_str_t joint = core_str_from_cstr(between);
    size_t length = strlen(step->place);
    if (length + joint.len + name.len >= sizeof step->place) return false;
    memcpy(step->place + length, joint.ptr, joint.len);
    memcpy(step->place + length + joint.len, name.ptr, name.len);
    step->place[length + joint.len + name.len] = '\0';
    return true;
}

static bool walk_left_out(const mockupplaces_step *step, core_str_t name) {
    if (core_str_eq(name, core_str_from_cstr("@metadata"))) return true;
    return step->place[0] == '\0' && core_str_eq(name, core_str_from_cstr("component"));
}

static bool walk_properties(mockupplaces_job *job, const mockupplaces_step *step, const json_value_t *properties) {
    for (size_t left = json_len(properties); left > 0; left--) {
        core_str_t name = json_key_at(properties, left - 1);
        mockupplaces_step inner = *step;
        if (walk_left_out(step, name)) continue;
        if (!mockupplaces_sound(name, "") || !walk_extend(&inner, step->place[0] == '\0' ? "" : ".", name)) return mockupplaces_fail(job, name, walk_name);
        if (!mockupplaces_push(job, &inner, json_at(properties, left - 1))) return false;
    }
    return true;
}

static bool walk_object(mockupplaces_job *job, const mockupplaces_step *step) {
    const json_value_t *properties = mockupplaces_get(step->schema, "properties");
    uint32_t before = job->waiting;
    if (json_len(properties) == 1 && core_str_eq(json_key_at(properties, 0), core_str_from_cstr("@path"))) {
        return mockupplaces_put(job, step, MOCKUPPLACES_BOUND);
    }
    if (!walk_properties(job, step, properties)) return false;
    if (job->waiting > before || step->place[0] == '\0') return true;
    return mockupplaces_fail(job, core_str_from_cstr(step->place), walk_unknown);
}

static bool walk_items(mockupplaces_job *job, const mockupplaces_step *step) {
    mockupplaces_step inner = *step;
    if (!walk_extend(&inner, "", core_str_from_cstr("[]"))) return mockupplaces_fail(job, core_str_from_cstr(step->place), walk_name);
    return mockupplaces_push(job, &inner, mockupplaces_get(step->schema, "items"));
}

static uint32_t walk_ways(const json_value_t *schema) {
    static const char *const ways[] = {"$ref", "oneOf", "anyOf", "allOf", "enum", "const", "properties", "items", "patternProperties", "prefixItems"};
    uint32_t count = 0;
    for (size_t index = 0; index < sizeof ways / sizeof *ways; index++) {
        if (mockupplaces_get(schema, ways[index]) != NULL) count++;
    }
    if (json_type(mockupplaces_get(schema, "additionalProperties")) == JSON_OBJECT) count++;
    if (json_type(mockupplaces_get(schema, "unevaluatedProperties")) == JSON_OBJECT) count++;
    return count;
}

static const json_value_t *walk_choices(const json_value_t *schema) {
    const json_value_t *choices = mockupplaces_get(schema, "oneOf");
    if (choices == NULL) choices = mockupplaces_get(schema, "anyOf");
    return choices == NULL ? mockupplaces_get(schema, "allOf") : choices;
}

static bool walk_branches(mockupplaces_job *job, const mockupplaces_step *step, const json_value_t *choices) {
    bool narrows = mockupplaces_get(step->schema, "allOf") != NULL;
    uint32_t before = job->waiting;
    for (size_t left = json_len(choices); left > 0; left--) {
        const json_value_t *branch = json_at(choices, left - 1);
        if (narrows && mockupplaces_get(branch, "if") != NULL && walk_ways(branch) == 0) continue;
        if (!mockupplaces_push(job, step, branch)) return false;
    }
    return job->waiting > before || mockupplaces_fail(job, core_str_from_cstr(step->place), walk_unknown);
}

static bool walk_is_word(const json_value_t *type) {
    static const char *const words[] = {"string", "number", "integer", "boolean", "null"};
    for (size_t index = 0; index < sizeof words / sizeof *words; index++) {
        if (mockupplaces_is(type, words[index])) return true;
    }
    return false;
}

static bool walk_is_plain(const json_value_t *type) {
    if (json_type(type) != JSON_ARRAY) return walk_is_word(type);
    for (size_t index = 0; index < json_len(type); index++) {
        if (!walk_is_word(json_at(type, index))) return false;
    }
    return json_len(type) > 0;
}

static bool walk_leaf(mockupplaces_job *job, const mockupplaces_step *step) {
    const json_value_t *schema = step->schema;
    bool chosen = mockupplaces_get(schema, "enum") != NULL || mockupplaces_get(schema, "const") != NULL;
    if (chosen || walk_is_plain(mockupplaces_get(schema, "type"))) return mockupplaces_put(job, step, MOCKUPPLACES_PLAIN);
    return mockupplaces_fail(job, core_str_from_cstr(step->place), walk_unknown);
}

static bool walk_step(mockupplaces_job *job, const mockupplaces_step *step) {
    const json_value_t *schema = step->schema;
    const json_value_t *choices = walk_choices(schema);
    if (json_type(schema) != JSON_OBJECT) return mockupplaces_fail(job, core_str_from_cstr(step->place), walk_unknown);
    if (walk_ways(schema) > 1) return mockupplaces_fail(job, core_str_from_cstr(step->place), "mixes two ways to give a type");
    if (mockupplaces_get(schema, "$ref") != NULL) return mockupplaces_follow(job, step);
    if (choices != NULL) return walk_branches(job, step, choices);
    if (mockupplaces_get(schema, "items") != NULL) return walk_items(job, step);
    if (mockupplaces_get(schema, "properties") != NULL) return walk_object(job, step);
    return walk_leaf(job, step);
}

bool mockupplaces_walk(mockupplaces_job *job, const json_value_t *document, const json_value_t *schema, const json_value_t *more) {
    mockupplaces_step step = {.document = document};
    job->row_count = 0;
    job->waiting = 0;
    if (!walk_properties(job, &step, more) || !mockupplaces_push(job, &step, schema)) return false;
    for (uint32_t steps = 1; job->waiting > 0; steps++) {
        job->waiting--;
        step = job->stack[job->waiting];
        if (step.depth > MOCKUPPLACES_DEPTH || steps > MOCKUPPLACES_STEPS) {
            return mockupplaces_fail(job, core_str_from_cstr(step.place), "goes round in circles or too deep");
        }
        if (!walk_step(job, &step)) return false;
    }
    return true;
}
