#include "tools/screenparts/src/screenparts_internal.h"

static const struct {
    const char *ref;
    screenparts_kind kind;
    uint8_t reserved[4];
} schema_refs[] = {
    {.ref = "common_types.json#/$defs/DynamicString", .kind = SCREENPARTS_WORDS},
    {.ref = "common_types.json#/$defs/Child", .kind = SCREENPARTS_CHILD},
    {.ref = "common_types.json#/$defs/ChildList", .kind = SCREENPARTS_CHILDREN},
    {.ref = "common_types.json#/$defs/Action", .kind = SCREENPARTS_PRESS},
    {.ref = "common_types.json#/$defs/DynamicBoolean", .kind = SCREENPARTS_SHOWN},
    {.ref = "#/$defs/Weight", .kind = SCREENPARTS_NUMBER},
};

static const struct {
    const char *way;
    screenparts_kind kind;
    uint8_t reserved[4];
} schema_ways[] = {
    {.way = "field", .kind = SCREENPARTS_FIELD},
    {.way = "fault", .kind = SCREENPARTS_FAULT},
    {.way = "written", .kind = SCREENPARTS_WRITTEN},
    {.way = "rows", .kind = SCREENPARTS_ROWS},
    {.way = "point", .kind = SCREENPARTS_POINT},
    {.way = "amount", .kind = SCREENPARTS_AMOUNT},
    {.way = "state", .kind = SCREENPARTS_STATE},
};

static const char *const schema_dynamic[] = {
    "common_types.json#/$defs/DynamicString",
    "common_types.json#/$defs/DynamicNumber",
    "common_types.json#/$defs/DynamicBoolean",
    "common_types.json#/$defs/DynamicStringList",
};

const json_value_t *screenparts_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

core_str_t screenparts_text(const json_value_t *value) {
    core_str_t text = {0};
    return json_get_str(value, &text) ? text : (core_str_t){0};
}

bool screenparts_has(const json_value_t *list, core_str_t text) {
    for (size_t index = 0; index < json_len(list); index++) {
        if (json_type(json_at(list, index)) == JSON_STRING && core_str_eq(screenparts_text(json_at(list, index)), text)) return true;
    }
    return false;
}

bool screenparts_fail(const screenparts_job *job, core_str_t part, core_str_t setting, const char *why) {
    core_buf_put_str(job->fault, part);
    if (setting.len > 0) core_buf_put_char(job->fault, '.');
    core_buf_put_str(job->fault, setting);
    core_buf_put_str(job->fault, core_str_from_cstr(": "));
    core_buf_put_str(job->fault, core_str_from_cstr(why));
    core_buf_put_char(job->fault, '\n');
    return false;
}

static bool schema_text_is(const json_value_t *value, const char *text) {
    return json_type(value) == JSON_STRING && core_str_eq(screenparts_text(value), core_str_from_cstr(text));
}

static const json_value_t *schema_property(const json_value_t *schema, core_str_t name) {
    const json_value_t *all = screenparts_get(schema, "allOf");
    const json_value_t *found = json_obj_get(screenparts_get(schema, "properties"), name);
    for (size_t index = 0; found == NULL && index < json_len(all); index++) {
        found = json_obj_get(screenparts_get(json_at(all, index), "properties"), name);
    }
    return found;
}

static bool schema_requires(const json_value_t *schema, core_str_t name) {
    const json_value_t *all = screenparts_get(schema, "allOf");
    bool found = screenparts_has(screenparts_get(schema, "required"), name);
    for (size_t index = 0; !found && index < json_len(all); index++) {
        found = screenparts_has(screenparts_get(json_at(all, index), "required"), name);
    }
    return found;
}

static const json_value_t *schema_part(const screenparts_job *job, screenparts_part *part) {
    const json_value_t *const catalogs[] = {job->basic, job->extra, job->form, job->chart};
    uint32_t found = 0;
    for (size_t index = 0; index < sizeof catalogs / sizeof *catalogs; index++) {
        const json_value_t *schema = json_obj_get(screenparts_get(catalogs[index], "components"), part->name);
        if (schema == NULL) continue;
        found++;
        part->schema = schema;
        part->catalog = index == 0 ? NULL : screenparts_get(catalogs[index], "catalogId");
    }
    return found > 1 ? NULL : part->schema;
}

bool screenparts_part_at(const screenparts_job *job, size_t index, screenparts_part *part) {
    const json_value_t *chosen = screenparts_get(job->selection, "parts");
    core_str_t name = json_key_at(chosen, index);
    *part = (screenparts_part){.name = name, .chosen = json_at(chosen, index)};
    bool one = schema_part(job, part) != NULL;
    if (part->schema == NULL) return screenparts_fail(job, name, (core_str_t){0}, "no schema has this part");
    if (!one) return screenparts_fail(job, name, (core_str_t){0}, "more than one schema has this part");
    if (json_type(part->chosen) != JSON_OBJECT) return screenparts_fail(job, name, (core_str_t){0}, "the selection is no object");
    return true;
}

static const json_value_t *schema_enum(const json_value_t *schema) {
    const json_value_t *any = screenparts_get(schema, "anyOf");
    const json_value_t *found = screenparts_get(schema, "enum");
    for (size_t index = 0; found == NULL && index < json_len(any); index++) found = screenparts_get(json_at(any, index), "enum");
    return found;
}

bool screenparts_takes(const json_value_t *schema, const char *kind) {
    const json_value_t *any = screenparts_get(schema, "anyOf");
    for (size_t index = 0; index < json_len(any); index++) {
        core_str_t name = {0};
        core_str_t ref = screenparts_text(screenparts_get(json_at(any, index), "$ref"));
        if (core_str_split_once(ref, core_str_from_cstr("$defs/"), &ref, &name) && core_str_eq(name, core_str_from_cstr(kind))) return true;
    }
    return false;
}

static bool schema_day(const json_value_t *schema) {
    core_str_t said = screenparts_text(screenparts_get(schema, "description"));
    bool day = core_str_find(said, core_str_from_cstr("ISO 8601")) < said.len;
    return day && schema_text_is(screenparts_get(schema, "$ref"), "common_types.json#/$defs/DynamicString");
}

static screenparts_kind schema_kind(const json_value_t *schema) {
    const json_value_t *ref = screenparts_get(schema, "$ref");
    if (json_type(schema_enum(schema)) == JSON_ARRAY) return SCREENPARTS_CHOICE;
    if (schema_day(schema)) return SCREENPARTS_DAY;
    if (json_type(screenparts_get(json_at(screenparts_get(schema, "oneOf"), 0), "enum")) == JSON_ARRAY) return SCREENPARTS_ICON;
    if (schema_text_is(screenparts_get(schema, "type"), "integer")) return SCREENPARTS_NUMBER;
    if (schema_text_is(screenparts_get(schema, "type"), "boolean")) return SCREENPARTS_FLAG;
    if (schema_text_is(screenparts_get(schema, "x-a2ui-url-context"), "media")) return SCREENPARTS_PICTURE;
    for (size_t index = 0; index < sizeof schema_refs / sizeof *schema_refs; index++) {
        if (schema_text_is(ref, schema_refs[index].ref)) return schema_refs[index].kind;
    }
    return SCREENPARTS_UNKNOWN;
}

static bool schema_is_dynamic(const json_value_t *schema) {
    for (size_t index = 0; index < sizeof schema_dynamic / sizeof *schema_dynamic; index++) {
        if (schema_text_is(screenparts_get(schema, "$ref"), schema_dynamic[index])) return true;
    }
    return false;
}

static screenparts_kind schema_way(const screenparts_setting *setting) {
    bool plain = schema_text_is(screenparts_get(setting->schema, "type"), "string");
    if (json_type(setting->chosen) == JSON_ARRAY && plain) return SCREENPARTS_CHOICE;
    for (size_t index = 0; index < sizeof schema_ways / sizeof *schema_ways; index++) {
        if (!schema_text_is(setting->chosen, schema_ways[index].way)) continue;
        bool fits = schema_is_dynamic(setting->schema) || (plain && schema_ways[index].kind == SCREENPARTS_WRITTEN);
        return fits ? schema_ways[index].kind : SCREENPARTS_UNKNOWN;
    }
    return schema_kind(setting->schema);
}

static bool schema_choices_known(const screenparts_setting *setting) {
    const json_value_t *known = schema_enum(setting->schema);
    for (size_t index = 0; known != NULL && index < json_len(setting->chosen); index++) {
        if (!screenparts_has(known, screenparts_text(json_at(setting->chosen, index)))) return false;
    }
    return json_len(setting->chosen) > 0;
}

static const char *schema_choice_mismatch(const screenparts_setting *setting) {
    if (json_type(setting->chosen) != JSON_ARRAY) return "needs the list of allowed choices";
    return schema_choices_known(setting) ? NULL : "the schema does not have all of these choices";
}

static const char *schema_number_mismatch(const screenparts_setting *setting) {
    int64_t most = 0;
    bool fits = json_get_i64(setting->chosen, &most) && most >= 1 && most <= UINT8_MAX;
    return fits ? NULL : "needs the highest number, 1 to 255";
}

static const char *schema_mismatch(const screenparts_setting *setting) {
    bool chosen = false;
    if (setting->kind == SCREENPARTS_UNKNOWN) return "the schema gives this setting a type the check does not know";
    if (setting->kind == SCREENPARTS_CHOICE) return schema_choice_mismatch(setting);
    if (setting->kind == SCREENPARTS_NUMBER) return schema_number_mismatch(setting);
    if (setting->kind >= SCREENPARTS_FIELD) return NULL;
    return json_get_bool(setting->chosen, &chosen) && chosen ? NULL : "is chosen with true";
}

static const json_value_t *schema_own(const screenparts_job *job, core_str_t part) {
    return json_obj_get(screenparts_get(job->selection, "own"), part);
}

bool screenparts_setting_at(const screenparts_job *job, const screenparts_part *part, size_t index, screenparts_setting *setting) {
    core_str_t name = json_key_at(part->chosen, index);
    const json_value_t *own = json_obj_get(schema_own(job, part->name), name);
    *setting = (screenparts_setting){.name = name, .chosen = json_at(part->chosen, index), .schema = schema_property(part->schema, name)};
    if (setting->schema != NULL && own != NULL) return screenparts_fail(job, part->name, name, "stands in the schema and in \"own\"");
    if (setting->schema == NULL) setting->schema = own;
    if (setting->schema == NULL) return screenparts_fail(job, part->name, name, "the schema has no such setting");
    setting->kind = schema_way(setting);
    const char *why = schema_mismatch(setting);
    return why == NULL || screenparts_fail(job, part->name, name, why);
}

bool screenparts_needed(const screenparts_job *job, const screenparts_part *part, core_str_t setting) {
    const json_value_t *ours = json_obj_get(screenparts_get(job->selection, "needed"), part->name);
    return schema_requires(part->schema, setting) || screenparts_has(ours, setting);
}

static bool schema_covered(const screenparts_job *job, const screenparts_part *part, const json_value_t *required) {
    const json_value_t *served = json_obj_get(screenparts_get(job->selection, "served"), part->name);
    for (size_t index = 0; index < json_len(required); index++) {
        core_str_t name = screenparts_text(json_at(required, index));
        if (core_str_eq(name, core_str_from_cstr("component")) || json_obj_get(part->chosen, name) != NULL) continue;
        if (screenparts_has(served, name)) continue;
        return screenparts_fail(job, part->name, name, "is needed, but the selection leaves it out");
    }
    return true;
}

bool screenparts_complete(const screenparts_job *job, const screenparts_part *part) {
    const json_value_t *all = screenparts_get(part->schema, "allOf");
    bool covered = schema_covered(job, part, screenparts_get(part->schema, "required"));
    for (size_t index = 0; covered && index < json_len(all); index++) {
        const json_value_t *ref = screenparts_get(json_at(all, index), "$ref");
        if (ref != NULL && !schema_text_is(ref, "common_types.json#/$defs/Checkable")) {
            return screenparts_fail(job, part->name, screenparts_text(ref), "stands on a schema the tool does not know");
        }
        covered = schema_covered(job, part, screenparts_get(json_at(all, index), "required"));
    }
    return covered && schema_covered(job, part, json_obj_get(screenparts_get(job->selection, "needed"), part->name));
}

bool screenparts_icons_known(const screenparts_job *job) {
    const json_value_t *icons = screenparts_get(job->selection, "icons");
    const json_value_t *icon = json_obj_get(screenparts_get(job->basic, "components"), core_str_from_cstr("Icon"));
    const json_value_t *known = screenparts_get(json_at(screenparts_get(schema_property(icon, core_str_from_cstr("name")), "oneOf"), 0), "enum");
    for (size_t index = 0; index < json_len(icons); index++) {
        core_str_t name = screenparts_text(json_at(icons, index));
        if (!screenparts_has(known, name)) return screenparts_fail(job, core_str_from_cstr("icons"), name, "the schema has no such icon");
    }
    return json_len(icons) > 0 || screenparts_fail(job, core_str_from_cstr("icons"), (core_str_t){0}, "the selection has none");
}

uint32_t screenparts_least(const screenparts_part *part, const screenparts_setting *setting) {
    int64_t least = 0;
    const bool given = json_get_i64(screenparts_get(setting->schema, "minimum"), &least);
    return given && part->schema != NULL && least >= 1 && least <= UINT8_MAX ? (uint32_t)least : 1;
}
