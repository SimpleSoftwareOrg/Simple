#include <string.h>

#include "lib/view/pressfields/src/pressfields_internal.h"

enum { READ_CLEAN_BYTES = 1024, READ_KEY_ROOM = 8 };

typedef struct read_typed {
    core_str_t text;
    bool sound;
    uint8_t reserved[7];
    char room[PRESSFIELDS_NUMBER_BYTES];
} read_typed;

static const form_sentence READ_ANOTHER_KIND = {"This cannot stand here."};

static void read_number(const pressfields_field *field, const json_value_t *value, read_typed *typed) {
    core_buf_t room;
    int64_t cents = 0;
    typed->sound = json_number_text(value, &typed->text);
    if (field->kind != PRESSFIELDS_MONEY) return;
    typed->sound = json_get_i64(value, &cents) && core_buf_init(&room, typed->room, sizeof typed->room) && pressfields_put_money(&room, cents);
    if (typed->sound) typed->text = core_buf_str(&room);
}

static bool read_nothing(const json_value_t *value) {
    return value == NULL || json_type(value) == JSON_NULL || (json_type(value) == JSON_ARRAY && json_len(value) == 0);
}

static void read_yes(const pressfields_field *field, bool yes, read_typed *typed) {
    typed->text = core_str_from_cstr(yes ? "true" : "false");
    typed->sound = field->kind == PRESSFIELDS_YES;
}

static void read_typed_of(const pressfields_field *field, const json_value_t *value, read_typed *typed) {
    bool yes = false;
    const json_value_t *one = json_type(value) == JSON_ARRAY && json_len(value) == 1 ? json_at(value, 0) : value;
    *typed = (read_typed){.sound = true};
    if (read_nothing(value) || json_get_str(one, &typed->text)) return;
    if (json_get_bool(one, &yes)) read_yes(field, yes, typed);
    else if (json_type(one) == JSON_NUMBER) read_number(field, one, typed);
    else typed->sound = false;
}

static bool read_known(const pressfields *fields, const pressfields_given *given) {
    if (given->fields != NULL && json_type(given->fields) != JSON_OBJECT) return false;
    for (size_t index = 0; index < json_len(given->fields); index++) {
        const pressfields_field *field = pressfields_named(fields, json_key_at(given->fields, index));
        if (field == NULL || field->filled == PRESSFIELDS_SERVER || field->kind == PRESSFIELDS_NOT_HERE) return false;
    }
    return true;
}

static void read_note(pressfields_faults *faults, const pressfields_field *field, const form_sentence *said) {
    if (faults->count >= PRESSFIELDS_MAX) return;
    faults->rows[faults->count] = (pressfields_fault){.name = field->name, .said = *said};
    faults->count++;
}

static bool read_one(const pressfields_field *field, const pressfields_given *given, const pressfields_put *put) {
    read_typed typed;
    const json_value_t *value = json_obj_get(given->fields, field->name);
    read_typed_of(field, value, &typed);
    *put->said = READ_ANOTHER_KIND;
    if (!typed.sound) return false;
    if (value == NULL && field->filled == PRESSFIELDS_THING) typed.text = given->thing;
    if (value == NULL && field->filled == PRESSFIELDS_SEEN) typed.text = given->seen;
    put->said->text[0] = '\0';
    form_rc found = typed.text.len == 0 && !field->required ? FORM_EMPTY : pressfields_value(field, typed.text, put);
    return found != FORM_FAULT;
}

__attribute__((noinline)) static bool read_member(const pressfields_field *field, const pressfields_given *given, core_buf_t *arguments, form_sentence *said) {
    static char trial_bytes[READ_CLEAN_BYTES];
    static char clean_bytes[READ_CLEAN_BYTES];
    core_buf_t trial;
    core_buf_t clean;
    json_writer_t writer;
    core_buf_start(&trial, trial_bytes, sizeof trial_bytes);
    core_buf_start(&clean, clean_bytes, sizeof clean_bytes);
    json_w_start(&writer, &trial);
    const pressfields_put put = {.writer = &writer, .clean = &clean, .said = said};
    if (!read_one(field, given, &put)) return false;
    if (core_buf_len(&trial) == 0) return true;
    if (core_buf_len(arguments) > 1) core_buf_put_char(arguments, ',');
    core_buf_put_char(arguments, '"');
    core_buf_put_str(arguments, field->name);
    core_buf_put_str(arguments, core_str_from_cstr("\":"));
    core_buf_put_str(arguments, core_buf_str(&trial));
    return json_w_done(&writer) && !core_buf_overflow(arguments);
}

pressfields_rc pressfields_read(const pressfields *fields, const pressfields_given *given, core_buf_t *arguments, pressfields_faults *faults) {
    static form_sentence said;
    memset(faults, 0, sizeof *faults);
    core_buf_truncate(arguments, 0);
    if (!read_known(fields, given)) return PRESSFIELDS_STRANGE;
    core_buf_put_char(arguments, '{');
    for (uint32_t index = 0; index < fields->count && index < PRESSFIELDS_MAX; index++) {
        const pressfields_field *field = &fields->rows[index];
        if (field->filled == PRESSFIELDS_SERVER || field->kind == PRESSFIELDS_NOT_HERE) continue;
        if (!read_member(field, given, arguments, &said)) read_note(faults, field, &said);
    }
    core_buf_put_char(arguments, '}');
    if (faults->count > 0) return PRESSFIELDS_FAULTS;
    return core_buf_overflow(arguments) ? PRESSFIELDS_STRANGE : PRESSFIELDS_READ;
}
