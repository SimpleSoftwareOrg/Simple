#include "lib/fmt/designform/src/designform_internal.h"
#include "lib/fmt/sha256/sha256.h"

static const designform_line *behind(const designform *form, const designform_line *after) {
    return after == NULL ? form->lines : after + 1;
}

const designform_line *designform_next(const designform *form, designform_word word, const designform_line *after) {
    for (const designform_line *line = behind(form, after); line < form->lines + form->count; line++) {
        if (line->word == word) return line;
    }
    return NULL;
}

const designform_line *designform_example_event(const designform *form, const designform_line *after) {
    const designform_line *line = behind(form, after);
    return line < form->lines + form->count && designform_is_example_event(line->word) ? line : NULL;
}

bool designform_field(core_str_t *rest, core_str_t *name, core_str_t *value) {
    core_str_t field;
    size_t place = 0;
    if (core_str_split_once(*rest, core_str_from_cstr(" "), &field, rest) && rest->len == 0) return false;
    while (place < field.len && field.ptr[place] != ':' && field.ptr[place] != '=') place++;
    if (place == field.len) return false;
    *name = (core_str_t){field.ptr, place};
    *value = (core_str_t){field.ptr + place + 1u, field.len - place - 1u};
    return true;
}

bool designform_listed(core_str_t *rest, core_str_t *event) {
    bool more = core_str_split_once(*rest, core_str_from_cstr(", "), event, rest);
    return event->len > 0 && !(more && rest->len == 0);
}

static bool has_example(const designform *form, core_str_t rule) {
    const designform_line *example = designform_next(form, DESIGNFORM_EXAMPLE, NULL);
    while (example != NULL && !core_str_eq(example->other, rule)) example = designform_next(form, DESIGNFORM_EXAMPLE, example);
    return example != NULL;
}

const designform_line *designform_rule_without_example(const designform *form, const designform_line *after) {
    const designform_line *rule = designform_next(form, DESIGNFORM_RULE, after);
    while (rule != NULL && has_example(form, rule->name)) rule = designform_next(form, DESIGNFORM_RULE, rule);
    return rule;
}

bool designform_hash(core_str_t text, uint8_t hash[DESIGNFORM_HASH_BYTES]) {
    return hash != NULL && (text.ptr != NULL || text.len == 0) && sha256_of(text.ptr, text.len, hash);
}
