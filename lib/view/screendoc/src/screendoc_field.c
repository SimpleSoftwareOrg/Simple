#include "lib/view/screendoc/src/screendoc_internal.h"

enum { FIELD_NAME_MAX = 64 };

const char screendoc_form[] = "form";
static const char field_at[] = "/form/";
static const char field_fault_at[] = "/form/faults/";
static const char *const field_binding[] = {"@path"};

static bool field_named(core_str_t path, const char *before_it, core_str_t *name) {
    core_str_t before = {0};
    return core_str_split_once(path, core_str_from_cstr(before_it), &before, name) && before.len == 0 && screendoc_name_sound(*name, FIELD_NAME_MAX) &&
           !core_str_eq(*name, core_str_from_cstr("faults"));
}

bool screendoc_field_of(const json_value_t *given, core_str_t *name) {
    return field_named(screendoc_text(screendoc_get(given, field_binding[0])), field_at, name);
}

static core_str_t field_filled_by(const json_value_t *part) {
    const screendoc_kind *kind = screendoc_kind_of(part);
    core_str_t name = {0};
    for (uint32_t index = 0; kind != NULL && index < kind->setting_count; index++) {
        if (kind->settings[index].kind != SCREENDOC_FIELD) continue;
        if (screendoc_field_of(screendoc_get(part, kind->settings[index].name), &name)) return name;
    }
    return (core_str_t){0};
}

const json_value_t *screendoc_field_input(const screendoc *doc, core_str_t name) {
    for (uint32_t index = 0; index < doc->part_count; index++) {
        if (core_str_eq(field_filled_by(doc->parts[index].value), name)) return doc->parts[index].value;
    }
    return NULL;
}

void screendoc_field_judge(const screendoc_spot *spot, const json_value_t *given) {
    core_str_t name = {0};
    if (spot->part->scope == SCREENDOC_ROW) {
        screendoc_row_field_judge(spot, given);
    } else if (!screendoc_field_of(given, &name) || json_len(given) != 1) {
        screendoc_say(spot->judge, spot->where, "is the place of a field in the form, {\"@path\":\"/form/name\"}: small letters, digits and _.");
    } else if (spot->part->scope != SCREENDOC_TOP) {
        screendoc_say(spot->judge, spot->where, "stands inside a list, so every row would write the same field. Put the input outside the list.");
    }
}

void screendoc_fault_judge(const screendoc_spot *spot, const json_value_t *given) {
    const screendoc *doc = spot->judge->doc;
    uint32_t child = screendoc_part_named(doc, screendoc_text(screendoc_get(spot->part->value, "child")));
    core_str_t name = {0};
    core_str_t path = screendoc_text(screendoc_get(given, field_binding[0]));
    if (!field_named(path, field_fault_at, &name) || json_len(given) != 1) {
        screendoc_say(spot->judge, spot->where, "is where the server says what is wrong with the field: {\"@path\":\"/form/faults/name\"}.");
        return;
    }
    core_str_t filled = child < doc->part_count ? field_filled_by(doc->parts[child].value) : (core_str_t){0};
    if (core_str_eq(filled, name)) return;
    screendoc_reason reason = {.before = "is for the field ", .given = name, .after = ", but the input inside fills another one."};
    screendoc_refuse(spot->judge, spot->where, &reason);
}

void screendoc_written_judge(const screendoc_spot *spot, const json_value_t *given) {
    if (json_type(given) == JSON_STRING) screendoc_literal(spot->judge, spot->where, screendoc_text(given));
    else screendoc_say(spot->judge, spot->where, "is written in the screen as text, never taken from the data.");
}
