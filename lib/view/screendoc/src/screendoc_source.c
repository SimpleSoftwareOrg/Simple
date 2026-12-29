#include "lib/view/screendoc/src/screendoc_internal.h"

enum { SOURCE_NAME_MAX = 32, SOURCE_VALUES_MAX = 16, SOURCE_VALUE_BYTES = 64 };

static const char *const source_keys[] = {"read", "args", "hide", "only", "rows"};

static screendoc_where source_where(const screendoc_source *source, const char *setting) {
    return (screendoc_where){.what = "source", .name = source->name, .setting = setting == NULL ? (core_str_t){0} : core_str_from_cstr(setting)};
}

static const screendoc_read *source_read_named(const screendoc_rules *rules, core_str_t name) {
    for (uint32_t index = 0; index < rules->read_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(rules->reads[index].name))) return &rules->reads[index];
    }
    return NULL;
}

static void source_read(screendoc_judge *judge, screendoc_source *source) {
    core_str_t name = screendoc_text(screendoc_get(source->value, "read"));
    screendoc_where where = source_where(source, "read");
    if (name.ptr == NULL) {
        screendoc_say(judge, where, "needs the name of a read as text.");
        return;
    }
    const char *why = rows_closed_why(judge->rules->closed, judge->rules->closed_count, name);
    if (why != NULL) {
        screendoc_refuse(judge, where, &(screendoc_reason){.before = "", .given = name, .after = " cannot be used: ", .more = why});
        return;
    }
    source->read = source_read_named(judge->rules, name);
    if (source->read != NULL) return;
    screendoc_names reads = screendoc_names_reads(judge->rules);
    screendoc_refuse(judge, where, &(screendoc_reason){.given = name, .before = "", .after = " is not a read.", .names = reads, .close = true});
}

static const screendoc_argument *source_argument(const screendoc_read *read, core_str_t name) {
    for (uint32_t index = 0; index < read->argument_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(read->arguments[index].name))) return &read->arguments[index];
    }
    return NULL;
}

static void source_arguments(screendoc_judge *judge, const screendoc_source *source, const json_value_t *given) {
    screendoc_where where = source_where(source, "args");
    if (!screendoc_only(judge, where, given, screendoc_names_arguments(source->read))) return;
    for (size_t index = 0; index < json_len(given); index++) {
        const screendoc_argument *argument = source_argument(source->read, json_key_at(given, index));
        if (argument == NULL) continue;
        where.setting = core_str_from_cstr(argument->name);
        screendoc_argument_judge(judge, where, argument, json_at(given, index));
    }
}

static bool source_values_sound(const json_value_t *values) {
    size_t count = json_len(values);
    if (json_type(values) != JSON_ARRAY || count == 0 || count > SOURCE_VALUES_MAX) return false;
    for (size_t index = 0; index < count; index++) {
        core_str_t value = screendoc_text(json_at(values, index));
        if (value.ptr == NULL || value.len > SOURCE_VALUE_BYTES) return false;
    }
    return true;
}

static void source_choice(screendoc_judge *judge, const screendoc_source *source, const char *which) {
    const json_value_t *given = screendoc_get(source->value, which);
    screendoc_where where = source_where(source, which);
    if (given == NULL || !screendoc_only(judge, where, given, screendoc_names_text(source->read->choose, source->read->choose_count))) return;
    for (size_t index = 0; index < json_len(given); index++) {
        if (source_values_sound(json_at(given, index))) continue;
        screendoc_say(judge, where, "is a list of 1 to 16 values as text for each column: {\"column\":[\"value\"]}.");
    }
}

const char screendoc_answers[] = "answers";

static void source_named(screendoc_judge *judge, const screendoc_source *source) {
    if (!screendoc_name_sound(source->name, SOURCE_NAME_MAX)) {
        screendoc_say(judge, source_where(source, NULL),
                      "needs a name of at most 32 small letters, digits and _, a letter first. It holds no __ and does not end in _.");
    }
    if (core_str_eq(source->name, core_str_from_cstr(screendoc_answers)) || core_str_eq(source->name, core_str_from_cstr("page"))) {
        screendoc_say(judge, source_where(source, NULL), "is a name the page keeps for itself.");
    }
    if (core_str_eq(source->name, core_str_from_cstr(screendoc_form))) {
        screendoc_say(judge, source_where(source, NULL), "is the name of the fields that a person fills.");
    }
}

void screendoc_source_judge(screendoc_judge *judge, screendoc_source *source) {
    source_named(judge, source);
    if (!screendoc_only(judge, source_where(source, NULL), source->value, screendoc_names_text(source_keys, sizeof source_keys / sizeof *source_keys))) return;
    source_read(judge, source);
    if (source->read == NULL) return;
    const json_value_t *rows = screendoc_get(source->value, "rows");
    const json_value_t *arguments = screendoc_get(source->value, "args");
    if (rows != NULL && !screendoc_within(rows, 1, SCREENDOC_ROWS_MAX)) {
        screendoc_say(judge, source_where(source, "rows"), "must be a whole number from 1 to 40.");
    }
    if (arguments != NULL) source_arguments(judge, source, arguments);
    source_choice(judge, source, "hide");
    source_choice(judge, source, "only");
}
