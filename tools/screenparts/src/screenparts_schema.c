#include "tools/screenparts/src/screenparts_internal.h"

static const char schema_number_ref[] = "common_types.json#/$defs/DynamicNumber";

static const struct {
    const char *ref;
    screenparts_kind kind;
    uint8_t reserved[4];
} schema_refs[] = {
    {.ref = "common_types.json#/$defs/DynamicString", .kind = SCREENPARTS_WORDS},
    {.ref = "common_types.json#/$defs/Child", .kind = SCREENPARTS_CHILD},
    {.ref = "common_types.json#/$defs/ChildList", .kind = SCREENPARTS_CHILDREN},
    {.ref = "common_types.json#/$defs/Action", .kind = SCREENPARTS_PRESS},
    {.ref = "#/$defs/Weight", .kind = SCREENPARTS_NUMBER},
};

const json_value_t *screenparts_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

core_str_t screenparts_text(const json_value_t *value) {
    core_str_t text = {0};
    json_get_str(value, &text);
    return text;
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

static const json_value_t *schema_component(const json_value_t *catalog, core_str_t name) {
    return json_obj_get(screenparts_get(catalog, "components"), name);
}

bool screenparts_part_at(const screenparts_job *job, size_t index, screenparts_part *part) {
    const json_value_t *chosen = screenparts_get(job->selection, "parts");
    core_str_t name = json_key_at(chosen, index);
    const json_value_t *const catalogs[] = {job->basic, job->extra, job->work};
    uint32_t found = 0;
    *part = (screenparts_part){.name = name, .chosen = json_at(chosen, index)};
    for (uint32_t place = 0; place < sizeof catalogs / sizeof *catalogs; place++) {
        const json_value_t *schema = schema_component(catalogs[place], name);
        if (schema == NULL) continue;
        found++;
        part->schema = schema;
        part->defs = screenparts_get(catalogs[place], "$defs");
        part->catalog = place == 0 ? NULL : screenparts_get(catalogs[place], "catalogId");
    }
    if (found == 0) return screenparts_fail(job, name, (core_str_t){0}, "no schema has this part");
    if (found > 1) return screenparts_fail(job, name, (core_str_t){0}, "more than one schema has this part");
    if (json_type(part->chosen) != JSON_OBJECT) return screenparts_fail(job, name, (core_str_t){0}, "the selection is no object");
    return true;
}

static const json_value_t *schema_named(const screenparts_part *part, const json_value_t *ref) {
    core_str_t text = screenparts_text(ref);
    core_str_t before = {0};
    core_str_t name = {0};
    if (!core_str_split_once(text, core_str_from_cstr("#/$defs/"), &before, &name) || before.len > 0) return NULL;
    return json_obj_get(part->defs, name);
}

static const json_value_t *schema_words_of(const screenparts_part *part, const json_value_t *schema) {
    const json_value_t *named = schema_named(part, screenparts_get(schema, "$ref"));
    const json_value_t *first = json_at(screenparts_get(named, "anyOf"), 0);
    const json_value_t *words = schema_named(part, screenparts_get(first, "$ref"));
    return json_type(screenparts_get(words, "enum")) == JSON_ARRAY ? words : schema;
}

static screenparts_kind schema_kind(const json_value_t *schema) {
    const json_value_t *ref = screenparts_get(schema, "$ref");
    if (json_type(screenparts_get(schema, "enum")) == JSON_ARRAY) return SCREENPARTS_CHOICE;
    if (json_type(screenparts_get(json_at(screenparts_get(schema, "oneOf"), 0), "enum")) == JSON_ARRAY) return SCREENPARTS_ICON;
    if (schema_text_is(screenparts_get(schema, "type"), "integer")) return SCREENPARTS_NUMBER;
    if (schema_text_is(screenparts_get(schema, "type"), "boolean")) return SCREENPARTS_FLAG;
    if (schema_text_is(screenparts_get(schema, "x-a2ui-url-context"), "media")) return SCREENPARTS_PICTURE;
    for (size_t index = 0; index < sizeof schema_refs / sizeof *schema_refs; index++) {
        if (schema_text_is(ref, schema_refs[index].ref)) return schema_refs[index].kind;
    }
    return SCREENPARTS_UNKNOWN;
}

static bool schema_choices_known(const screenparts_setting *setting) {
    const json_value_t *known = screenparts_get(setting->schema, "enum");
    for (size_t index = 0; index < json_len(setting->chosen); index++) {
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
    return json_get_bool(setting->chosen, &chosen) && chosen ? NULL : "is chosen with true";
}

static const char *schema_named_kind(screenparts_setting *setting) {
    core_str_t chosen = screenparts_text(setting->chosen);
    bool written = core_str_eq(chosen, core_str_from_cstr("written")) && setting->kind == SCREENPARTS_WORDS;
    bool share = core_str_eq(chosen, core_str_from_cstr("share")) && schema_text_is(screenparts_get(setting->schema, "$ref"), schema_number_ref);
    if (!written && !share) return "\"written\" needs a text in the schema, \"share\" a number from the data";
    setting->kind = written ? SCREENPARTS_WRITTEN : SCREENPARTS_SHARE;
    return NULL;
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
    setting->schema = schema_words_of(part, setting->schema);
    setting->kind = schema_kind(setting->schema);
    bool named = json_type(setting->chosen) == JSON_STRING;
    const char *why = named ? schema_named_kind(setting) : schema_mismatch(setting);
    return why == NULL || screenparts_fail(job, part->name, name, why);
}

bool screenparts_needed(const screenparts_job *job, const screenparts_part *part, core_str_t setting) {
    const json_value_t *ours = json_obj_get(screenparts_get(job->selection, "needed"), part->name);
    return schema_requires(part->schema, setting) || screenparts_has(ours, setting);
}

static bool schema_covered(const screenparts_job *job, const screenparts_part *part, const json_value_t *required) {
    for (size_t index = 0; index < json_len(required); index++) {
        core_str_t name = screenparts_text(json_at(required, index));
        if (core_str_eq(name, core_str_from_cstr("component")) || json_obj_get(part->chosen, name) != NULL) continue;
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
    int64_t least = 1;
    json_get_i64(screenparts_get(setting->schema, "minimum"), &least);
    return part->schema != NULL && least >= 1 && least <= UINT8_MAX ? (uint32_t)least : 1;
}
