#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/face/src/face_deed_internal.h"

enum { FIRST_PART = 1, LAST_PART = 2 };

bool deed_same(const char *left, const char *right) {
    if (left == NULL || right == NULL) return left == right;
    return strcmp(left, right) == 0;
}

size_t deed_letters(const char *text) {
    size_t letters = 0;
    for (size_t index = 0; text != NULL && text[index] != '\0'; index++) {
        if (((unsigned char)text[index] & ~UTF8_CONTINUATION_MASK) != UTF8_CONTINUATION) letters++;
    }
    return letters;
}

const face_field *deed_field_named(const face_deed *deed, const char *argument) {
    for (uint32_t index = 0; index < deed->field_count; index++) {
        if (deed_same(deed->fields[index].argument, argument)) return &deed->fields[index];
    }
    return NULL;
}

bool deed_fixes(const face_deed *deed, const char *argument) {
    for (uint32_t index = 0; index < FACE_FIXED; index++) {
        if (deed->fixed[index].argument != NULL && deed_same(deed->fixed[index].argument, argument)) return true;
    }
    return false;
}

static bool field_chooses(const face_field *field) {
    return field->kind == FACE_CHOICE || field->kind == FACE_CHOICES;
}

static bool field_choices_shaped(const face_field *field) {
    if (field->choice_count > FACE_FIELD_CHOICES_MAX || (field->choices == NULL) != (field->choice_count == 0)) return false;
    if (field_chooses(field) != (field->choice_count > 0)) return false;
    for (uint32_t index = 0; index < field->choice_count; index++) {
        if (deed_letters(field->choices[index].sent) == 0 || deed_letters(field->choices[index].shown) == 0) return false;
    }
    return true;
}

static bool field_limits_shaped(const face_field *field) {
    bool written = field->kind == FACE_WORDS || field->kind == FACE_LONG || field->kind == FACE_TEXT;
    if (written != (field->byte_limit > 0) || field->low > field->high) return false;
    if ((field->kind == FACE_ROWS) != (field->row_limit > 0) && field->kind != FACE_PICK) return false;
    return (field->kind == FACE_PICK) == (field->picker != NULL);
}

static bool field_words_shaped(const face_field *field) {
    if (deed_letters(field->argument) == 0 || deed_letters(field->label) == 0) return false;
    return deed_letters(field->hint) <= FACE_HINT_LETTERS;
}

static bool field_values_shaped(const face_field *field) {
    if (field->kind < FACE_WORDS || field->kind > FACE_ROWS || field->unit > FACE_UNIT_UTC) return false;
    if (field->required > FACE_REQUIRED_WHEN_NEW || field->left_out > FACE_WHOLE_LIST) return false;
    return field->part >= FIRST_PART && field->part <= LAST_PART;
}

static bool field_shaped(const face_deed *deed, const face_field *field) {
    if (field->when.argument != NULL && deed_field_named(deed, field->when.argument) == NULL) return false;
    if (!field_words_shaped(field) || !field_values_shaped(field)) return false;
    return field_choices_shaped(field) && field_limits_shaped(field);
}

bool deed_fields_shaped(const deed_work *work) {
    const face_deed *deed = work->deed;
    if (deed->field_count > FACE_FIELDS_MAX || (deed->fields == NULL) != (deed->field_count == 0)) return false;
    for (uint32_t index = 0; index < deed->field_count; index++) {
        if (!field_shaped(deed, &deed->fields[index])) return false;
        if (deed_field_named(deed, deed->fields[index].argument) != &deed->fields[index]) return false;
    }
    return true;
}

bool deed_old_values_seen(const deed_work *work) {
    for (uint32_t index = 0; index < work->deed->field_count; index++) {
        const face_field *field = &work->deed->fields[index];
        if (field->left_out != FACE_STAYS && field->from_column == NULL) return false;
    }
    return true;
}

static bool schema_has_choice(const face_deed_argument *argument, const char *sent) {
    for (uint32_t index = 0; index < argument->choice_count; index++) {
        if (deed_same(argument->choices[index], sent)) return true;
    }
    return argument->choice_count == 0;
}

static bool schema_holds(const face_deed_argument *argument, const face_field *field) {
    if (argument->byte_limit > 0 && field->byte_limit > argument->byte_limit) return false;
    if (argument->high > argument->low && (field->low < argument->low || field->high > argument->high)) return false;
    if (argument->required && field->required != FACE_REQUIRED) return false;
    for (uint32_t index = 0; index < field->choice_count; index++) {
        if (!schema_has_choice(argument, field->choices[index].sent)) return false;
    }
    return true;
}

static const face_deed_argument *schema_argument(const deed_work *work, const char *name) {
    for (size_t index = 0; index < work->facts->argument_count; index++) {
        const face_deed_argument *argument = &work->facts->arguments[index];
        if (deed_same(argument->action, work->deed->action) && deed_same(argument->argument, name)) return argument;
    }
    return NULL;
}

static bool schema_filled(const deed_work *work) {
    for (size_t index = 0; index < work->facts->argument_count; index++) {
        const face_deed_argument *argument = &work->facts->arguments[index];
        if (!argument->required || !deed_same(argument->action, work->deed->action)) continue;
        if (deed_field_named(work->deed, argument->argument) == NULL && !deed_fixes(work->deed, argument->argument)) return false;
    }
    return true;
}

bool deed_agrees_with_schema(const deed_work *work) {
    if (work->deed->served == 0) return true;
    for (uint32_t index = 0; index < work->deed->field_count; index++) {
        const face_field *field = &work->deed->fields[index];
        const face_deed_argument *argument = schema_argument(work, field->argument);
        if (argument == NULL || !schema_holds(argument, field)) return false;
    }
    for (uint32_t index = 0; index < FACE_FIXED; index++) {
        const char *name = work->deed->fixed[index].argument;
        if (name != NULL && schema_argument(work, name) == NULL) return false;
    }
    return schema_filled(work);
}

static uint32_t fields_shown_by(const face_deed *deed, uint8_t part, face_when when) {
    uint32_t shown = 0;
    for (uint32_t index = 0; index < deed->field_count; index++) {
        const face_field *field = &deed->fields[index];
        if (field->part != part || !deed_same(field->when.argument, when.argument)) continue;
        if (when.argument == NULL || when.value == NULL || deed_same(field->when.value, when.value)) shown++;
    }
    return shown;
}

static uint32_t fields_shown_most(const face_deed *deed, uint8_t part, const face_field *ruler) {
    uint32_t most = 0;
    if (ruler->kind == FACE_CHOICES) return fields_shown_by(deed, part, (face_when){.argument = ruler->argument});
    for (uint32_t index = 0; index < deed->field_count; index++) {
        const face_when *when = &deed->fields[index].when;
        if (when->argument == NULL || !deed_same(when->argument, ruler->argument)) continue;
        uint32_t shown = fields_shown_by(deed, part, *when);
        if (shown > most) most = shown;
    }
    return most;
}

static uint32_t fields_seen(const face_deed *deed, uint8_t part) {
    uint32_t seen = fields_shown_by(deed, part, (face_when){0});
    for (uint32_t index = 0; index < deed->field_count; index++) seen += fields_shown_most(deed, part, &deed->fields[index]);
    return seen;
}

bool deed_fields_fit(const deed_work *work) {
    return fields_seen(work->deed, FIRST_PART) <= FACE_FIELDS_SEEN_MAX && fields_seen(work->deed, LAST_PART) <= FACE_FIELDS_SEEN_MAX;
}

static bool field_for_people(const face_field *field) {
    if (!face_deed_word_for_people(field->label) || !face_deed_word_for_people(field->hint)) return false;
    for (uint32_t index = 0; index < field->choice_count; index++) {
        if (!face_deed_word_for_people(field->choices[index].shown)) return false;
    }
    return true;
}

bool deed_fields_for_people(const deed_work *work) {
    for (uint32_t index = 0; index < work->deed->field_count; index++) {
        if (!field_for_people(&work->deed->fields[index])) return false;
    }
    return true;
}

bool deed_money_has_unit(const deed_work *work) {
    for (uint32_t index = 0; index < work->deed->field_count; index++) {
        const face_field *field = &work->deed->fields[index];
        if (field->kind == FACE_MONEY && field->unit != FACE_UNIT_CENTS && field->unit != FACE_UNIT_EURO) return false;
    }
    return true;
}

bool deed_text_stands(const deed_work *work) {
    bool old_text = false;
    for (uint32_t index = 0; index < work->deed->field_count; index++) {
        const face_field *field = &work->deed->fields[index];
        if (field->kind == FACE_TEXT && field->from_column != NULL) old_text = true;
    }
    return old_text == (work->deed->text_of != NULL);
}
