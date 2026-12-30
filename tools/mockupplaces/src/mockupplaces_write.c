#include <string.h>

#include "tools/mockupplaces/src/mockupplaces_internal.h"

enum { WRITE_NAME_MOST = 127 };

static const char write_name[] = "has a name the table cannot hold";
static const core_str_t write_none = {0};

static const struct {
    const char *mark;
    const char *effect;
} write_marks[] = {
    {.mark = "computes", .effect = "MOCKUP_COMPUTES"},
    {.mark = "opens", .effect = "MOCKUP_OPENS"},
    {.mark = "asks", .effect = "MOCKUP_ASKS"},
};

const json_value_t *mockupplaces_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

core_str_t mockupplaces_text(const json_value_t *value) {
    core_str_t text = {0};
    (void)json_get_str(value, &text);
    return text;
}

bool mockupplaces_is(const json_value_t *value, const char *text) {
    return json_type(value) == JSON_STRING && core_str_eq(mockupplaces_text(value), core_str_from_cstr(text));
}

bool mockupplaces_sound(core_str_t name, const char *more) {
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_@";
    if (name.len == 0 || name.len > WRITE_NAME_MOST) return false;
    for (size_t index = 0; index < name.len; index++) {
        core_str_t sign = {.ptr = name.ptr + index, .len = 1};
        if (core_str_find(core_str_from_cstr(letters), sign) != CORE_NPOS) continue;
        if (core_str_find(core_str_from_cstr(more), sign) == CORE_NPOS) return false;
    }
    return true;
}

static void write_place(const mockupplaces_job *job, core_str_t place) {
    core_buf_put_str(job->fault, job->owner);
    if (job->owner.len > 0 && place.len > 0) core_buf_put_char(job->fault, '.');
    core_buf_put_str(job->fault, place);
    core_buf_put_str(job->fault, core_str_from_cstr(": "));
}

bool mockupplaces_fail(const mockupplaces_job *job, core_str_t place, const char *why) {
    write_place(job, place);
    core_buf_put_str(job->fault, core_str_from_cstr(why));
    core_buf_put_char(job->fault, '\n');
    return false;
}

bool mockupplaces_fail_type(const mockupplaces_job *job, core_str_t place, core_str_t type) {
    write_place(job, place);
    core_buf_put_str(job->fault, type);
    core_buf_put_str(job->fault, core_str_from_cstr(" is a type the program does not know\n"));
    return false;
}

static const json_value_t *write_read(mockupplaces_job *job, core_arena_t *arena, core_str_t text, const char *name) {
    const json_value_t *root = NULL;
    job->owner = core_str_from_cstr(name);
    if (json_parse(arena, text, NULL, (json_output_t){&root, NULL}) == JSON_OK && json_type(root) == JSON_OBJECT) return root;
    (void)mockupplaces_fail(job, write_none, "is no JSON object, or is too long");
    return NULL;
}

static bool write_catalog_sound(mockupplaces_job *job, uint32_t number) {
    core_str_t name = mockupplaces_text(mockupplaces_get(job->catalogs[number], "catalogId"));
    job->owner = name;
    if (!mockupplaces_sound(name, ".:/-")) return mockupplaces_fail(job, write_none, write_name);
    if (json_len(mockupplaces_get(job->catalogs[number], "components")) == 0) return mockupplaces_fail(job, write_none, "has no component");
    for (uint32_t before = 0; before < number; before++) {
        core_str_t other = mockupplaces_text(mockupplaces_get(job->catalogs[before], "catalogId"));
        if (core_str_eq(name, other)) return mockupplaces_fail(job, write_none, "is there twice");
    }
    return true;
}

static bool write_inputs(mockupplaces_job *job, const mockupplaces_input *input) {
    job->owner = core_str_from_cstr("catalogs");
    if (input->catalog_count == 0 || input->catalog_count > MOCKUPPLACES_CATALOGS) return mockupplaces_fail(job, write_none, "are none, or too many");
    job->common = write_read(job, input->arena, input->common, "common types");
    if (job->common == NULL) return false;
    job->extensions = write_read(job, input->arena, input->extensions, "extensions");
    if (job->extensions == NULL) return false;
    job->functions = write_read(job, input->arena, input->functions, "functions");
    if (job->functions == NULL) return false;
    for (uint32_t number = 0; number < input->catalog_count; number++) {
        job->catalogs[number] = write_read(job, input->arena, input->catalogs[number], "catalog");
        if (job->catalogs[number] == NULL || !write_catalog_sound(job, number)) return false;
        job->catalog_count++;
    }
    return true;
}

static bool write_extensions_known(mockupplaces_job *job) {
    const json_value_t *components = mockupplaces_get(job->catalogs[0], "components");
    for (size_t index = 0; index < json_len(job->extensions); index++) {
        job->owner = json_key_at(job->extensions, index);
        if (json_obj_get(components, job->owner) != NULL) continue;
        return mockupplaces_fail(job, write_none, "has more properties, but no schema has this component");
    }
    return true;
}

static void write_rows(mockupplaces_job *job, uint32_t number, bool places) {
    if (places) {
        mockupplaces_print_places(job);
    } else {
        mockupplaces_print_component(job, job->components == 0 ? write_none : job->owner, number);
    }
    job->first += job->row_count;
    job->components++;
}

static bool write_component(mockupplaces_job *job, uint32_t number, size_t index) {
    const json_value_t *components = mockupplaces_get(job->catalogs[number], "components");
    job->owner = json_key_at(components, index);
    const json_value_t *more = number == 0 ? json_obj_get(job->extensions, job->owner) : NULL;
    if (!mockupplaces_sound(job->owner, "")) return mockupplaces_fail(job, write_none, write_name);
    if (!mockupplaces_walk(job, job->catalogs[number], json_at(components, index), more)) return false;
    return job->row_count > 0 || mockupplaces_fail(job, write_none, "has no place at all");
}

static bool write_components(mockupplaces_job *job, bool places) {
    const json_value_t *every = mockupplaces_get(mockupplaces_get(job->common, "$defs"), "ComponentCommon");
    job->owner = core_str_from_cstr("every component");
    job->first = 0;
    job->components = 0;
    mockupplaces_print_open(job, places ? "place" : "component");
    if (!mockupplaces_walk(job, job->common, every, NULL)) return false;
    write_rows(job, 0, places);
    for (uint32_t number = 0; number < job->catalog_count; number++) {
        size_t count = json_len(mockupplaces_get(job->catalogs[number], "components"));
        for (size_t index = 0; index < count; index++) {
            if (!write_component(job, number, index)) return false;
            write_rows(job, number, places);
        }
    }
    mockupplaces_print_close(job, places ? "place" : "component", places ? job->first : job->components);
    return true;
}

static const char *write_effect(const json_value_t *mark) {
    for (size_t index = 0; index < sizeof write_marks / sizeof *write_marks; index++) {
        if (mockupplaces_is(mark, write_marks[index].mark)) return write_marks[index].effect;
    }
    return NULL;
}

static bool write_function(mockupplaces_job *job, uint32_t number, size_t index) {
    const json_value_t *functions = mockupplaces_get(job->catalogs[number], "functions");
    const json_value_t *marks = json_obj_get(job->functions, mockupplaces_text(mockupplaces_get(job->catalogs[number], "catalogId")));
    job->owner = json_key_at(functions, index);
    const json_value_t *mark = json_obj_get(marks, job->owner);
    const char *effect = write_effect(mark);
    if (!mockupplaces_sound(job->owner, "")) return mockupplaces_fail(job, write_none, write_name);
    if (mark == NULL) return mockupplaces_fail(job, write_none, "is a function without a mark");
    if (effect == NULL) return mockupplaces_fail(job, write_none, "has a mark that is not computes, opens or asks");
    if (mockupplaces_is(mark, "computes") && mockupplaces_is(mockupplaces_get(json_at(functions, index), "returnType"), "void")) {
        return mockupplaces_fail(job, write_none, "gives nothing back, so it does not only compute");
    }
    mockupplaces_print_function(job, job->owner, number, effect);
    job->marked++;
    return true;
}

static bool write_functions(mockupplaces_job *job) {
    mockupplaces_print_open(job, "function");
    for (uint32_t number = 0; number < job->catalog_count; number++) {
        size_t count = json_len(mockupplaces_get(job->catalogs[number], "functions"));
        for (size_t index = 0; index < count; index++) {
            if (!write_function(job, number, index)) return false;
        }
    }
    mockupplaces_print_close(job, "function", job->marked);
    return true;
}

static const json_value_t *write_find(const mockupplaces_job *job, core_str_t name) {
    for (uint32_t number = 0; number < job->catalog_count; number++) {
        if (core_str_eq(name, mockupplaces_text(mockupplaces_get(job->catalogs[number], "catalogId")))) return job->catalogs[number];
    }
    return NULL;
}

static bool write_marks_used(mockupplaces_job *job) {
    for (size_t index = 0; index < json_len(job->functions); index++) {
        const json_value_t *marks = json_at(job->functions, index);
        job->owner = json_key_at(job->functions, index);
        const json_value_t *catalog = write_find(job, job->owner);
        if (catalog == NULL) return mockupplaces_fail(job, write_none, "has marks, but no schema");
        for (size_t mark = 0; mark < json_len(marks); mark++) {
            job->owner = json_key_at(marks, mark);
            if (json_obj_get(mockupplaces_get(catalog, "functions"), job->owner) != NULL) continue;
            return mockupplaces_fail(job, write_none, "has a mark, but no schema has this function");
        }
    }
    return true;
}

static bool write_all(mockupplaces_job *job, const mockupplaces_input *input) {
    if (!write_inputs(job, input) || !write_extensions_known(job)) return false;
    mockupplaces_print_head(job);
    if (!write_components(job, true) || !write_components(job, false)) return false;
    if (!write_functions(job) || !write_marks_used(job)) return false;
    job->owner = core_str_from_cstr("table");
    return !core_buf_overflow(job->source) || mockupplaces_fail(job, write_none, "is longer than the room for it");
}

bool mockupplaces_write(const mockupplaces_input *input, core_buf_t *source, core_buf_t *fault) {
    mockupplaces_job *job = core_arena_alloc(input->arena, sizeof *job, _Alignof(mockupplaces_job));
    if (job == NULL) {
        core_buf_put_str(fault, core_str_from_cstr("arena: is too small\n"));
        return false;
    }
    memset(job, 0, sizeof *job);
    job->source = source;
    job->fault = fault;
    return write_all(job, input);
}
