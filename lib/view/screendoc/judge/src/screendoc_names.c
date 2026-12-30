#include "lib/view/screendoc/judge/screendoc_judge.h"

static core_str_t names_text_at(const void *list, uint32_t index) {
    const char *const *names = list;
    return core_str_from_cstr(names[index]);
}

static core_str_t names_read_at(const void *list, uint32_t index) {
    const screendoc_read *reads = list;
    return core_str_from_cstr(reads[index].name);
}

static core_str_t names_parameter_at(const void *list, uint32_t index) {
    const screendoc_parameter *parameters = list;
    return core_str_from_cstr(parameters[index].name);
}

static core_str_t names_argument_at(const void *list, uint32_t index) {
    const screendoc_argument *arguments = list;
    return core_str_from_cstr(arguments[index].name);
}

static core_str_t names_kind_at(const void *list, uint32_t index) {
    const screendoc_kind *kinds = list;
    return core_str_from_cstr(kinds[index].name);
}

static core_str_t names_setting_at(const void *list, uint32_t index) {
    const screendoc_setting *settings = list;
    return core_str_from_cstr(settings[index].name);
}

static core_str_t names_source_at(const void *list, uint32_t index) {
    const screendoc_source *sources = list;
    return sources[index].name;
}

static core_str_t names_row_at(const void *list, uint32_t index) {
    const screendoc_part *part = list;
    const rows_table *table = part->table;
    uint32_t place = 0;
    if (part->scope == SCREENDOC_LINE) return core_str_from_cstr("text");
    for (uint32_t column = 0; column < table->column_count; column++) {
        if (table->columns[column].shape != part->shape) continue;
        if (place == index) return core_str_from_cstr(table->columns[column].name);
        place++;
    }
    for (uint32_t inner = 0; inner < table->list_count; inner++) {
        if (table->lists[inner].parent != part->shape) continue;
        if (place == index) return core_str_from_cstr(table->lists[inner].name);
        place++;
    }
    return core_str_from_cstr("");
}

static core_str_t names_state_at(const void *list, uint32_t index) {
    const rows_field *field = list;
    core_str_t left = core_str_from_cstr(field->states);
    core_str_t word = {0};
    for (uint32_t place = 0; place <= index; place++) {
        if (!rows_state_next(&left, &word)) return core_str_from_cstr("");
    }
    return word;
}

static core_str_t names_press_at(const void *list, uint32_t index) {
    const screendoc_rules *rules = list;
    if (index < rules->press_count) return core_str_from_cstr(rules->presses[index].name);
    return core_str_from_cstr(screendoc_moves[index - rules->press_count].name);
}

typedef core_str_t (*names_way)(const void *list, uint32_t index);

static const names_way names_ways[] = {
    [SCREENDOC_NAMES_TEXT] = names_text_at,         [SCREENDOC_NAMES_READS] = names_read_at,       [SCREENDOC_NAMES_PARAMETERS] = names_parameter_at,
    [SCREENDOC_NAMES_ARGUMENTS] = names_argument_at, [SCREENDOC_NAMES_KINDS] = names_kind_at,       [SCREENDOC_NAMES_SETTINGS] = names_setting_at,
    [SCREENDOC_NAMES_SOURCES] = names_source_at,     [SCREENDOC_NAMES_ROW] = names_row_at,          [SCREENDOC_NAMES_STATES] = names_state_at,
    [SCREENDOC_NAMES_PRESSES] = names_press_at,
};

core_str_t screendoc_names_at(const screendoc_names *names, uint32_t index) {
    return names_ways[names->kind](names->list, index);
}

static uint32_t names_row_count(const screendoc_part *part) {
    uint32_t count = part->scope == SCREENDOC_LINE ? 1 : 0;
    if (part->scope != SCREENDOC_ROW) return count;
    for (uint32_t column = 0; column < part->table->column_count; column++) {
        if (part->table->columns[column].shape == part->shape) count++;
    }
    for (uint32_t inner = 0; inner < part->table->list_count; inner++) {
        if (part->table->lists[inner].parent == part->shape) count++;
    }
    return count;
}

screendoc_where screendoc_at(const char *what) {
    return (screendoc_where){.what = what};
}

screendoc_names screendoc_names_text(const char *const *list, uint32_t count) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_TEXT, .list = list, .count = count};
}

screendoc_names screendoc_names_reads(const screendoc_rules *rules) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_READS, .list = rules->reads, .count = rules->read_count};
}

screendoc_names screendoc_names_parameters(const screendoc_rules *rules) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_PARAMETERS, .list = rules->parameters, .count = rules->parameter_count};
}

screendoc_names screendoc_names_arguments(const screendoc_read *read) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_ARGUMENTS, .list = read->arguments, .count = read->argument_count};
}

screendoc_names screendoc_names_kinds(void) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_KINDS, .list = screendoc_kinds, .count = screendoc_kind_count};
}

screendoc_names screendoc_names_settings(const screendoc_kind *kind) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_SETTINGS, .list = kind->settings, .count = kind->setting_count};
}

screendoc_names screendoc_names_sources(const screendoc *doc) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_SOURCES, .list = doc->sources, .count = doc->source_count};
}

screendoc_names screendoc_names_row(const screendoc_part *part) {
    return (screendoc_names){.kind = SCREENDOC_NAMES_ROW, .list = part, .count = names_row_count(part)};
}

screendoc_names screendoc_names_presses(const screendoc_rules *rules) {
    uint32_t moves = rules->moves ? screendoc_move_count : 0;
    return (screendoc_names){.kind = SCREENDOC_NAMES_PRESSES, .list = rules, .count = rules->press_count + moves};
}

screendoc_names screendoc_names_states(const rows_field *field) {
    core_str_t left = core_str_from_cstr(field->states);
    core_str_t word = {0};
    uint32_t count = 0;
    while (rows_state_next(&left, &word)) count++;
    return (screendoc_names){.kind = SCREENDOC_NAMES_STATES, .list = field, .count = count};
}

bool screendoc_names_have(const screendoc_names *names, core_str_t name) {
    for (uint32_t index = 0; index < names->count; index++) {
        if (core_str_eq(name, screendoc_names_at(names, index))) return true;
    }
    return false;
}
