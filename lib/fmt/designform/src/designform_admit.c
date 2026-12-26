#include "lib/fmt/designform/src/designform_internal.h"

static uint32_t count_of(const designform *form, uint32_t word) {
    uint32_t count = 0;
    for (uint32_t place = 0; place < form->count; place++) count += form->lines[place].word == word ? 1u : 0u;
    return count;
}

static bool has_name(const designform *form, uint32_t word, core_str_t name) {
    for (uint32_t place = 0; place < form->count; place++) {
        if (form->lines[place].word == word && core_str_eq(form->lines[place].name, name)) return true;
    }
    return false;
}

static bool has_pair(const designform *form, const designform_line *line) {
    for (uint32_t place = 0; place < form->count; place++) {
        const designform_line *old = &form->lines[place];
        if (old->word == line->word && core_str_eq(old->name, line->name) && core_str_eq(old->other, line->other)) return true;
    }
    return false;
}

static bool admit_example_event(const designform *form, const designform_line *line, const designform_cursor *cursor) {
    uint32_t place = form->count;
    uint32_t events = 0;
    bool when_twice = false;
    while (place > 0 && designform_is_example_event(form->lines[place - 1u].word)) {
        place--;
        events++;
        when_twice = when_twice || (line->word == DESIGNFORM_WHEN && form->lines[place].word == DESIGNFORM_WHEN);
    }
    if (place == 0 || form->lines[place - 1u].word != DESIGNFORM_EXAMPLE) return designform_refuse(cursor, DESIGNFORM_OUT_OF_PLACE, 0);
    return (events < DESIGNFORM_EXAMPLE_EVENTS && !when_twice) || designform_refuse(cursor, DESIGNFORM_TOO_MANY, 0);
}

static bool admit_part(const designform *form, const designform_line *line, const designform_cursor *cursor) {
    bool root = line->other.len == 0;
    if (root ? count_of(form, DESIGNFORM_PART) == 0 : has_name(form, DESIGNFORM_PART, line->other)) return true;
    return designform_refuse(cursor, DESIGNFORM_NO_PARENT, (size_t)(line->other.ptr - cursor->line.ptr));
}

static bool stands_beside(const designform *form, const designform_line *line) {
    if (line->word == DESIGNFORM_CHILD) return count_of(form, DESIGNFORM_MODULE) == 0;
    return line->word != DESIGNFORM_MODULE || count_of(form, DESIGNFORM_CHILD) == 0;
}

bool designform_admit(const designform *form, const designform_line *line, const designform_cursor *cursor) {
    const designform_row *row = &designform_rows[line->word];
    if (designform_is_example_event(line->word)) return admit_example_event(form, line, cursor);
    if (row->once != MANY && (row->once == ONE_PAIR ? has_pair(form, line) : has_name(form, line->word, line->name))) {
        return designform_refuse(cursor, DESIGNFORM_TWICE, (size_t)(line->name.ptr - cursor->line.ptr));
    }
    if (count_of(form, line->word) == row->most) return designform_refuse(cursor, DESIGNFORM_TOO_MANY, 0);
    if (!stands_beside(form, line)) return designform_refuse(cursor, DESIGNFORM_OUT_OF_PLACE, 0);
    return line->word != DESIGNFORM_PART || admit_part(form, line, cursor);
}

static bool example_whole(const designform *form, const designform_line *example, designform_refusal *why) {
    bool when = false;
    bool expects = false;
    designform_cursor cursor = {.number = example->number, .why = why};
    const designform_line *event = designform_example_event(form, example);
    if (!has_name(form, DESIGNFORM_RULE, example->other)) {
        size_t place = sizeof "example " - 1u + (size_t)(example->other.ptr - example->name.ptr);
        return designform_refuse(&cursor, DESIGNFORM_NO_RULE, place);
    }
    for (; event != NULL; event = designform_example_event(form, event)) {
        when = when || event->word == DESIGNFORM_WHEN;
        expects = expects || event->word == DESIGNFORM_THEN || event->word == DESIGNFORM_NEVER;
    }
    return (when && expects) || designform_refuse(&cursor, DESIGNFORM_MISSING, 0);
}

bool designform_whole(const designform *form, const designform_cursor *end) {
    if (form->kind == DESIGNFORM_NO_KIND) return designform_refuse(end, DESIGNFORM_MISSING, 0);
    for (uint32_t word = 0; word < DESIGNFORM_WORDS; word++) {
        const designform_row *row = &designform_rows[word];
        if (designform_fits_kind(row, form->kind) && count_of(form, word) < row->least) {
            return designform_refuse(end, DESIGNFORM_MISSING, 0);
        }
    }
    for (uint32_t place = 0; place < form->count; place++) {
        const designform_line *line = &form->lines[place];
        if (line->word == DESIGNFORM_EXAMPLE && !example_whole(form, line, end->why)) return false;
    }
    return true;
}
