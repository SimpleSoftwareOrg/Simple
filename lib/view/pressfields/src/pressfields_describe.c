#include <string.h>

#include "lib/view/pressfields/src/pressfields_internal.h"

static const int64_t DESCRIBE_AMOUNT_MOST = 1000000000;

static const json_value_t *describe_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

static bool describe_is(const json_value_t *value, const char *word) {
    core_str_t text = {0};
    return json_get_str(value, &text) && core_str_eq(text, core_str_from_cstr(word));
}

static const pressfields_hint *describe_hint(const pressfields_action *action, core_str_t name) {
    for (uint32_t index = 0; index < action->hint_count; index++) {
        if (action->hints[index].cell == NULL && core_str_eq(name, core_str_from_cstr(action->hints[index].argument))) return &action->hints[index];
    }
    return NULL;
}

static bool describe_required(const json_value_t *root, core_str_t name) {
    const json_value_t *list = describe_get(root, "required");
    core_str_t one = {0};
    for (size_t index = 0; index < json_len(list); index++) {
        if (json_get_str(json_at(list, index), &one) && core_str_eq(one, name)) return true;
    }
    return false;
}

static uint8_t describe_kind(const json_value_t *type, const json_value_t *choices) {
    if (choices != NULL) return describe_is(type, "string") && json_len(choices) <= PRESSFIELDS_CHOICES_MAX ? PRESSFIELDS_CHOICE : PRESSFIELDS_NOT_HERE;
    if (describe_is(type, "string")) return PRESSFIELDS_WORDS;
    if (describe_is(type, "integer")) return PRESSFIELDS_NUMBER;
    if (describe_is(type, "number")) return PRESSFIELDS_DECIMAL;
    return describe_is(type, "boolean") ? PRESSFIELDS_YES : PRESSFIELDS_NOT_HERE;
}

static bool describe_kind_fits(uint8_t declared, uint8_t hinted, bool is_array) {
    if (hinted == PRESSFIELDS_ROWS) return is_array;
    if (hinted == PRESSFIELDS_AS_DECLARED || hinted == declared || hinted == PRESSFIELDS_NOT_HERE) return true;
    if (hinted == PRESSFIELDS_MONEY) return declared == PRESSFIELDS_DECIMAL;
    if (hinted == PRESSFIELDS_LONG || hinted == PRESSFIELDS_DAY || hinted == PRESSFIELDS_MONTH || hinted == PRESSFIELDS_CLOCK) {
        return declared == PRESSFIELDS_WORDS;
    }
    return false;
}

static bool describe_bound(const json_value_t *property, const char *key, int64_t *bound) {
    const json_value_t *given = describe_get(property, key);
    return given == NULL || json_get_i64(given, bound);
}

static bool describe_range(pressfields_field *field, const json_value_t *property) {
    return describe_bound(property, "minimum", &field->low) && describe_bound(property, "maximum", &field->high) && field->low <= field->high;
}

static bool describe_amount(pressfields_field *field, const json_value_t *property) {
    int64_t unit = field->kind == PRESSFIELDS_MONEY ? PRESSFIELDS_CENTS : PRESSFIELDS_THOUSANDTHS;
    field->low = -DESCRIBE_AMOUNT_MOST;
    field->high = DESCRIBE_AMOUNT_MOST;
    if (!describe_range(field, property) || field->low < -DESCRIBE_AMOUNT_MOST || field->high > DESCRIBE_AMOUNT_MOST) return false;
    field->low *= unit;
    field->high *= unit;
    return true;
}

static bool describe_limits(pressfields_field *field, const json_value_t *property) {
    if (field->kind == PRESSFIELDS_DECIMAL || field->kind == PRESSFIELDS_MONEY) return describe_amount(field, property);
    field->low = 0;
    field->high = UINT32_MAX;
    return field->kind != PRESSFIELDS_NUMBER || describe_range(field, property);
}

static bool describe_length(const json_value_t *property, const char *key, uint32_t *bytes) {
    int64_t length = *bytes;
    if (!describe_bound(property, key, &length) || length < 0 || length > UINT16_MAX) return false;
    *bytes = length & UINT16_MAX;
    return true;
}

static bool describe_choices_sound(const json_value_t *choices) {
    core_str_t one = {0};
    for (size_t index = 0; index < json_len(choices); index++) {
        if (!json_get_str(json_at(choices, index), &one) || one.len == 0) return false;
    }
    return choices == NULL || json_len(choices) > 0;
}

static bool describe_hinted(pressfields_field *field, const pressfields_hint *hint, bool is_array) {
    if (hint == NULL) return true;
    if (!describe_kind_fits(field->kind, hint->kind, is_array) || hint->filled > PRESSFIELDS_SERVER) return false;
    if (hint->kind != PRESSFIELDS_AS_DECLARED) field->kind = hint->kind;
    if (hint->byte_limit > 0) field->byte_limit = hint->byte_limit;
    field->read = hint->read;
    field->filled = hint->filled;
    return true;
}

static bool describe_sizes(pressfields_field *field, const json_value_t *property) {
    return describe_choices_sound(field->choices) && describe_limits(field, property) &&
           describe_length(property, "maxLength", &field->byte_limit) && describe_length(property, "minLength", &field->byte_least);
}

static void describe_least(pressfields_field *field, const pressfields_hint *hint) {
    if (hint != NULL && field->kind == PRESSFIELDS_NUMBER && hint->least > field->low) field->low = hint->least;
}

bool pressfields_describe_one(pressfields_field *field, const json_value_t *property, const pressfields_hint *hint) {
    const json_value_t *type = describe_get(property, "type");
    field->choices = describe_get(property, "enum");
    field->kind = describe_kind(type, field->choices);
    field->byte_limit = PRESSFIELDS_WORDS_BYTES;
    if (!describe_hinted(field, hint, describe_is(type, "array"))) return false;
    if (field->kind != PRESSFIELDS_ROWS && !describe_sizes(field, property)) return false;
    describe_least(field, hint);
    if (field->filled == PRESSFIELDS_THING || field->filled == PRESSFIELDS_SEEN) field->required = true;
    return field->kind != PRESSFIELDS_NOT_HERE || !field->required;
}

static bool describe_hint_stands(const pressfields *fields, const pressfields_hint *hint) {
    const pressfields_field *field = pressfields_named(fields, core_str_from_cstr(hint->argument));
    if (field == NULL) return false;
    if (hint->cell == NULL) return true;
    if (field->kind != PRESSFIELDS_ROWS) return false;
    if (hint->kind == PRESSFIELDS_NOT_HERE && (hint->flags & PRESSFIELDS_HINT_DISPLAY) != 0) return true;
    return pressfields_cell_named(field, core_str_from_cstr(hint->cell)) != NULL;
}

static bool describe_hints_stand(const pressfields *fields, const pressfields_action *action) {
    for (uint32_t index = 0; index < action->hint_count; index++) {
        if (!describe_hint_stands(fields, &action->hints[index])) return false;
    }
    return true;
}

static bool describe_field(pressfields_field *field, const json_value_t *property, const pressfields_action *action, core_arena_t *arena) {
    if (!pressfields_describe_one(field, property, describe_hint(action, field->name))) return false;
    if (field->kind != PRESSFIELDS_ROWS) return true;
    return pressfields_describe_rows(field, property, action, arena);
}

bool pressfields_describe(pressfields *fields, const pressfields_action *action, core_arena_t *arena) {
    const json_value_t *root = NULL;
    const json_value_t *properties;
    memset(fields, 0, sizeof *fields);
    if (action->schema == NULL || json_parse(arena, core_str_from_cstr(action->schema), NULL, (json_output_t){&root, NULL}) != JSON_OK) return false;
    properties = describe_get(root, "properties");
    if (!describe_is(describe_get(root, "type"), "object") || json_type(properties) != JSON_OBJECT || json_len(properties) > PRESSFIELDS_MAX) return false;
    for (size_t index = 0; index < json_len(properties); index++) {
        pressfields_field *field = &fields->rows[index];
        field->name = json_key_at(properties, index);
        field->required = describe_required(root, field->name);
        if (!describe_field(field, json_at(properties, index), action, arena)) return false;
        fields->count++;
    }
    return describe_hints_stand(fields, action);
}

const pressfields_field *pressfields_named(const pressfields *fields, core_str_t name) {
    for (uint32_t index = 0; index < fields->count && index < PRESSFIELDS_MAX; index++) {
        if (core_str_eq(fields->rows[index].name, name)) return &fields->rows[index];
    }
    return NULL;
}

const char *pressfields_kind_word(uint8_t kind) {
    static const char *const words[] = {"", "words", "long_words", "number", "decimal", "money", "yes_no", "choice", "day", "month", "clock",
                                        "not_here", "rows"};
    return kind < sizeof words / sizeof words[0] ? words[kind] : "";
}
