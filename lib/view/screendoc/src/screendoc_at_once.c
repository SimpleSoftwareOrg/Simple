#include "lib/view/screendoc/src/screendoc_internal.h"

enum { ONCE_CALL_KEYS = 2, ONCE_CHOOSE_KEYS = 3 };

static bool once_is(const json_value_t *value, const char *key, const char *wanted) {
    return core_str_eq(screendoc_text(screendoc_get(value, key)), core_str_from_cstr(wanted));
}

static bool once_path(const json_value_t *value, const char *path) {
    return json_len(value) == 1 && once_is(value, "@path", path);
}

static const json_value_t *once_args(const json_value_t *value, const char *call, size_t count) {
    const json_value_t *args = screendoc_get(value, "args");
    return json_len(value) == ONCE_CALL_KEYS && once_is(value, "@call", call) && json_len(args) == count ? args : NULL;
}

static bool once_done(const json_value_t *when, const screendoc_at_once *once) {
    const json_value_t *args = once_args(when, "juiEqual", ONCE_CALL_KEYS);
    return args != NULL && once_path(screendoc_get(args, "a"), once->state) && once_is(args, "b", once->done);
}

static bool once_words(const json_value_t *words, const screendoc_press *press) {
    if (core_str_eq(screendoc_text(words), core_str_from_cstr(press->word))) return true;
    const json_value_t *args = once_args(words, "juiChoose", ONCE_CHOOSE_KEYS);
    return args != NULL && once_done(screendoc_get(args, "if"), press->at_once) && once_is(args, "then", press->at_once->done_word) &&
           once_is(args, "else", press->word);
}

static bool once_label(const screendoc_judge *judge, uint32_t place, const screendoc_press *press) {
    const screendoc_part *label = NULL;
    for (uint32_t index = 0; index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        if (part->button != place + 1) continue;
        if (label != NULL) return false;
        label = part;
    }
    if (label == NULL || !screendoc_is(label->value, "Text") || screendoc_get(label->value, "@accessibility") != NULL) return false;
    return screendoc_get(judge->doc->parts[place].value, "@accessibility") == NULL && once_words(screendoc_get(label->value, "text"), press);
}

static bool once_there(const json_value_t *when, const screendoc_at_once *once) {
    const json_value_t *args = once_args(when, "required", 1);
    return when == NULL || (args != NULL && once_path(screendoc_get(args, "value"), once->list));
}

static bool once_holds(const screendoc *doc, uint32_t number, const screendoc_part *button) {
    uint32_t above = button->above;
    while (above != 0 && above != number) above = doc->parts[above - 1].above;
    return above == number;
}

static bool once_always(const screendoc *doc, const screendoc_part *part, const screendoc_part *button, const screendoc_at_once *once) {
    uint32_t number = part->above;
    while (!once_holds(doc, number, button)) {
        if (!once_there(screendoc_get(doc->parts[number - 1].value, "juiShown"), once)) return false;
        number = doc->parts[number - 1].above;
    }
    return true;
}

static bool once_shown(const screendoc_judge *judge, const screendoc_part *button, const screendoc_at_once *once) {
    const rows_list *list = rows_table_list(button->table, button->shape, core_str_from_cstr(once->list));
    for (uint32_t index = 0; list != NULL && index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        bool line = part->source == button->source && part->scope == SCREENDOC_ROW && part->shape == list->shape;
        if (!line || !screendoc_is(part->value, "Text") || !once_path(screendoc_get(part->value, "text"), once->words)) continue;
        if (once_always(judge->doc, part, button, once)) return true;
    }
    return false;
}

void screendoc_at_once_named(const screendoc_spot *spot, const screendoc_press *press) {
    screendoc_reason reason = {.before = "starts what is done at once, without a question, so a screen gives it no values. Its button stands in a row of ",
                               .given = core_str_from_cstr(press->at_once->read),
                               .after = ", its event is \"_press\", and tap, thing and seen come from this row."};
    screendoc_refuse(spot->judge, spot->where, &reason);
}

const screendoc_press *screendoc_at_once_of(const screendoc_judge *judge, const screendoc_part *button) {
    const json_value_t *event = screendoc_get(screendoc_get(button->value, "action"), "event");
    if (!judge->rules->moves || button->scope != SCREENDOC_ROW || !once_is(event, "name", "_press")) return NULL;
    const screendoc_read *read = judge->doc->sources[button->source].read;
    for (uint32_t index = 0; read != NULL && index < judge->rules->press_count; index++) {
        const screendoc_press *press = &judge->rules->presses[index];
        if (press->at_once != NULL && core_str_eq(core_str_from_cstr(press->at_once->read), core_str_from_cstr(read->name))) return press;
    }
    return NULL;
}

void screendoc_at_once_judge(screendoc_judge *judge, uint32_t place, const screendoc_press *press) {
    const screendoc_part *button = &judge->doc->parts[place];
    screendoc_where where = {.what = "part", .name = button->name};
    if (!once_label(judge, place, press)) {
        screendoc_reason reason = {.before = "is done at once, without a question, so its words come from the action: one Text that says only ",
                                   .given = core_str_from_cstr(press->word),
                                   .after = ", nothing beside it and no \"@accessibility\"."};
        screendoc_refuse(judge, where, &reason);
    }
    if (once_shown(judge, button, press->at_once)) return;
    screendoc_reason reason = {.before = "is done at once, without a question, so it stands only on a screen that shows what it is about, under no "
                                         "juiShown but the one that asks whether the list is there: a Text with the column ",
                               .given = core_str_from_cstr(press->at_once->words),
                               .after = " of the list ",
                               .more = press->at_once->list};
    screendoc_refuse(judge, where, &reason);
}
