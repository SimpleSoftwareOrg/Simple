#include "tools/mockupplaces/src/mockupplaces_internal.h"

static const struct {
    const char *name;
    mockupplaces_kind kind;
    uint8_t reserved[4];
} types_known[] = {
    {.name = "ComponentId", .kind = MOCKUPPLACES_PART},
    {.name = "Child", .kind = MOCKUPPLACES_PART},
    {.name = "ChildList", .kind = MOCKUPPLACES_PARTS},
    {.name = "Action", .kind = MOCKUPPLACES_ACTION},
    {.name = "DynamicValue", .kind = MOCKUPPLACES_BOUND},
    {.name = "DynamicString", .kind = MOCKUPPLACES_BOUND},
    {.name = "DynamicNumber", .kind = MOCKUPPLACES_BOUND},
    {.name = "DynamicBoolean", .kind = MOCKUPPLACES_BOUND},
    {.name = "DynamicStringList", .kind = MOCKUPPLACES_BOUND},
    {.name = "DataBinding", .kind = MOCKUPPLACES_BOUND},
    {.name = "FunctionCall", .kind = MOCKUPPLACES_BOUND},
    {.name = "Checkable", .kind = MOCKUPPLACES_OPEN},
    {.name = "CheckRule", .kind = MOCKUPPLACES_OPEN},
    {.name = "ComponentCommon", .kind = MOCKUPPLACES_OPEN},
    {.name = "AccessibilityAttributes", .kind = MOCKUPPLACES_OPEN},
};

static bool types_find(core_str_t name, mockupplaces_kind *kind) {
    for (size_t index = 0; index < sizeof types_known / sizeof *types_known; index++) {
        if (!core_str_eq(name, core_str_from_cstr(types_known[index].name))) continue;
        *kind = types_known[index].kind;
        return true;
    }
    return false;
}

static bool types_after(core_str_t text, const char *before, core_str_t *name) {
    core_str_t head = core_str_from_cstr(before);
    if (!core_str_starts_with(text, head)) return false;
    *name = (core_str_t){.ptr = text.ptr + head.len, .len = text.len - head.len};
    return true;
}

bool mockupplaces_follow(mockupplaces_job *job, const mockupplaces_step *step) {
    core_str_t type = mockupplaces_text(mockupplaces_get(step->schema, "$ref"));
    core_str_t place = core_str_from_cstr(step->place);
    core_str_t name = {0};
    mockupplaces_step next = *step;
    mockupplaces_kind kind = MOCKUPPLACES_OPEN;
    if (types_after(type, "common_types.json#/$defs/", &name)) {
        next.document = job->common;
    } else if (!types_after(type, "#/$defs/", &name)) {
        return mockupplaces_fail_type(job, place, type);
    }
    if (next.document == job->common && !types_find(name, &kind)) return mockupplaces_fail_type(job, place, type);
    if (kind != MOCKUPPLACES_OPEN) return mockupplaces_put(job, step, kind);
    const json_value_t *found = json_obj_get(mockupplaces_get(next.document, "$defs"), name);
    return found == NULL ? mockupplaces_fail_type(job, place, type) : mockupplaces_push(job, &next, found);
}
