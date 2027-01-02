#include "lib/view/screendoc/src/screendoc_internal.h"

enum { RULES_NAME_MAX = 64, RULES_FIELDS_MAX = 32 };

static bool rules_text(const char *text) {
    return text != NULL && core_str_from_cstr(text).len > 0 && core_str_from_cstr(text).len <= RULES_NAME_MAX;
}

static bool rules_choices(const screendoc_argument *argument) {
    if (argument->kind != SCREENDOC_ARGUMENT_CHOICE) return argument->choices == NULL && argument->choice_count == 0;
    if (argument->choices == NULL || argument->choice_count == 0 || argument->choice_count > SCREENDOC_CHOICES_MAX) return false;
    for (uint32_t index = 0; index < argument->choice_count; index++) {
        if (!rules_text(argument->choices[index])) return false;
    }
    return true;
}

static bool rules_bounds(const screendoc_argument *argument) {
    if (argument->least < 0 || argument->least > argument->most) return false;
    if (argument->kind == SCREENDOC_ARGUMENT_NUMBER || argument->kind == SCREENDOC_ARGUMENT_PLACE) return true;
    if (argument->kind != SCREENDOC_ARGUMENT_PICK && argument->kind != SCREENDOC_ARGUMENT_WORDS) return argument->most == 0;
    return argument->least > 0 && argument->most <= SCREENDOC_ARGUMENT_BYTES;
}

static bool rules_arguments(const screendoc_read *read) {
    for (uint32_t index = 0; index < read->argument_count; index++) {
        const screendoc_argument *argument = &read->arguments[index];
        if (!rules_text(argument->name) || argument->kind > SCREENDOC_ARGUMENT_PLACE) return false;
        if (!rules_bounds(argument) || !rules_choices(argument)) return false;
    }
    return true;
}

static bool rules_parameter_twice(const screendoc_rules *rules, uint32_t place) {
    for (uint32_t index = 0; index < place; index++) {
        if (core_str_eq(core_str_from_cstr(rules->parameters[index].name), core_str_from_cstr(rules->parameters[place].name))) return true;
    }
    return false;
}

static bool rules_parameters(const screendoc_rules *rules) {
    if (rules->parameter_count > SCREENDOC_PARAMETERS_MAX) return false;
    for (uint32_t index = 0; index < rules->parameter_count; index++) {
        const screendoc_parameter *parameter = &rules->parameters[index];
        if (!rules_text(parameter->name) || parameter->kind > SCREENDOC_ARGUMENT_PLACE) return false;
        if (rules_parameter_twice(rules, index)) return false;
    }
    return true;
}

static bool rules_links(const screendoc_rules *rules) {
    if (rules->link_count > SCREENDOC_LINKS_MAX || (rules->link_count > 0 && (rules->links == NULL || !rules->moves))) return false;
    for (uint32_t index = 0; index < rules->link_count; index++) {
        if (rules->links[index] == NULL) return false;
        if (!screendoc_name_sound(core_str_from_cstr(rules->links[index]), SCREENDOC_LINK_NAME_BYTES)) return false;
    }
    return true;
}

static bool rules_columns(const screendoc_read *read) {
    for (uint32_t index = 0; index < read->choose_count; index++) {
        if (rows_table_column(read->table, read->table->shape, core_str_from_cstr(read->choose[index])) == NULL) return false;
    }
    if (read->says == NULL) return rows_table_facts(read->table);
    return rules_text(read->says) && rows_table_column(read->table, read->table->shape, core_str_from_cstr(read->says)) != NULL;
}

static bool rules_read(const screendoc_rules *rules, const screendoc_read *read) {
    if (!rules_text(read->name) || !rows_table_sound(read->table)) return false;
    if (read->table->column_count > SCREENDOC_COLUMNS_MAX || read->table->list_count > SCREENDOC_LISTS_MAX) return false;
    if (rows_closed_why(rules->closed, rules->closed_count, core_str_from_cstr(read->name)) != NULL) return false;
    return rules_arguments(read) && rules_columns(read);
}

static bool rules_shown(const screendoc_press *press) {
    if (press->names_screen && (press->word != NULL || press->shown != NULL)) return false;
    if (press->shown == NULL) return press->word == NULL;
    for (uint32_t index = 0; index < press->take_count; index++) {
        if (core_str_eq(core_str_from_cstr(press->takes[index]), core_str_from_cstr(press->shown))) return true;
    }
    return false;
}

static bool rules_bits_fit(uint32_t bits, uint32_t count) {
    return count == RULES_FIELDS_MAX || (bits >> count) == 0;
}

static bool rules_fields_masks_ok(const screendoc_press *press, uint32_t count) {
    uint32_t used = press->money | press->days;
    if ((press->money & press->days) != 0 || (used & press->ids) != 0 || ((used | press->ids) & press->lists) != 0) return false;
    return rules_bits_fit(press->money, count) && rules_bits_fit(press->days, count) && rules_bits_fit(press->ids, count) &&
           rules_bits_fit(press->lists, count);
}

static bool rules_fields(const screendoc_press *press) {
    uint32_t count = (uint32_t)press->take_count + press->may_count;
    if (press->names_screen || press->shown != NULL || press->says != NULL || press->word == NULL || count > RULES_FIELDS_MAX) return false;
    return rules_fields_masks_ok(press, count);
}

static bool rules_take_twice(const screendoc_press *press, uint32_t place) {
    for (uint32_t index = 0; index < place; index++) {
        if (core_str_eq(core_str_from_cstr(press->takes[index]), core_str_from_cstr(press->takes[place]))) return true;
    }
    return false;
}

static bool rules_takes(const screendoc_press *press) {
    uint32_t count = press->take_count + (press->fields ? press->may_count : 0u);
    for (uint32_t index = 0; index < count; index++) {
        if (!rules_text(press->takes[index]) || rules_take_twice(press, index)) return false;
    }
    return true;
}

static bool rules_answer_words(const screendoc_answer *answer) {
    if (!rules_text(answer->when_true) || !rules_text(answer->when_false) || !rules_text(answer->flag)) return false;
    return !core_str_eq(core_str_from_cstr(answer->when_true), core_str_from_cstr(answer->when_false));
}

static bool rules_may_take(const screendoc_press *press, core_str_t name) {
    uint32_t count = press->take_count + (press->fields ? press->may_count : 0u);
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(core_str_from_cstr(press->takes[index]), name)) return true;
    }
    return false;
}

static bool rules_answer(const screendoc_press *press) {
    const screendoc_answer *answer = press->answer;
    if (answer == NULL) return true;
    if (press->word == NULL || press->says != NULL || press->at_once != NULL) return false;
    return rules_answer_words(answer) && rules_may_take(press, core_str_from_cstr(answer->flag));
}

static bool rules_press_words(const screendoc_press *press) {
    if (press->word == NULL ? press->says != NULL : !rules_text(press->word)) return false;
    if (!rules_answer(press)) return false;
    return press->says == NULL || rules_text(press->says);
}

static bool rules_identity(const rows_table *table, const char *name) {
    const rows_field *field = rows_table_column(table, table->shape, core_str_from_cstr(name));
    return field != NULL && field->kind == ROWS_COLUMN_IDENTITY;
}

static bool rules_row_starts(const rows_table *table, const screendoc_at_once *once) {
    const rows_list *list = rows_table_list(table, table->shape, core_str_from_cstr(once->list));
    const rows_field *state = rows_table_column(table, table->shape, core_str_from_cstr(once->state));
    if (list == NULL || rows_table_column(table, list->shape, core_str_from_cstr(once->words)) == NULL) return false;
    if (state == NULL || state->kind != ROWS_COLUMN_STATE) return false;
    const screendoc_names states = screendoc_names_states(state);
    if (!screendoc_names_have(&states, core_str_from_cstr(once->done))) return false;
    return rules_identity(table, "tap") && rules_identity(table, "thing") && rules_identity(table, "seen");
}

static bool rules_at_once_texts(const screendoc_at_once *once) {
    return rules_text(once->read) && rules_text(once->list) && rules_text(once->words) && rules_text(once->state) && rules_text(once->done) &&
           rules_text(once->done_word);
}

static uint32_t rules_at_once_of(const screendoc_rules *rules, const char *read) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < rules->press_count; index++) {
        const screendoc_at_once *once = rules->presses[index].at_once;
        if (once != NULL && once->read != NULL && core_str_eq(core_str_from_cstr(once->read), core_str_from_cstr(read))) count++;
    }
    return count;
}

static bool rules_at_once(const screendoc_rules *rules, const screendoc_press *press) {
    const screendoc_at_once *once = press->at_once;
    if (once == NULL) return true;
    if (!rules->moves || !press->fields || !rules_at_once_texts(once) || rules_at_once_of(rules, once->read) != 1) return false;
    for (uint32_t index = 0; index < rules->read_count; index++) {
        const screendoc_read *read = &rules->reads[index];
        if (core_str_eq(core_str_from_cstr(read->name), core_str_from_cstr(once->read))) return rules_row_starts(read->table, once);
    }
    return false;
}

static bool rules_nonfield_press(const screendoc_press *press) {
    if (press->money != 0 || press->days != 0 || press->ids != 0 || press->lists != 0) return false;
    return press->take_count > 0 && rules_shown(press);
}

static bool rules_press(const screendoc_press *press) {
    if (!rules_takes(press) || !rules_press_words(press)) return false;
    if (!rules_text(press->name) || screendoc_move_named(core_str_from_cstr(press->name)) != NULL) return false;
    return press->fields ? rules_fields(press) : rules_nonfield_press(press);
}

bool screendoc_rules_sound(const screendoc_rules *rules) {
    for (uint32_t index = 0; index < rules->read_count; index++) {
        if (!rules_read(rules, &rules->reads[index])) return false;
    }
    for (uint32_t index = 0; index < rules->press_count; index++) {
        if (!rules_press(&rules->presses[index]) || !rules_at_once(rules, &rules->presses[index])) return false;
    }
    return rules_parameters(rules) && rules_links(rules);
}
