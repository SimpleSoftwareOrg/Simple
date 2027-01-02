#include <string.h>

#include "lib/view/pressfields/src/pressfields_internal.h"

static const form_sentence READ_ANOTHER_KIND = {"This cannot stand here."};

static void read_number(const pressfields_field *field, const json_value_t *value, pressfields_typed *typed) {
    core_buf_t room;
    int64_t cents = 0;
    typed->sound = json_number_text(value, &typed->text);
    if (field->kind != PRESSFIELDS_MONEY) return;
    typed->sound = json_get_i64(value, &cents) && core_buf_init(&room, typed->room, sizeof typed->room) && pressfields_put_money(&room, cents);
    if (typed->sound) typed->text = core_buf_str(&room);
}

bool pressfields_is_empty(const json_value_t *value) {
    return value == NULL || json_type(value) == JSON_NULL || (json_type(value) == JSON_ARRAY && json_len(value) == 0);
}

static void read_yes(const pressfields_field *field, bool yes, pressfields_typed *typed) {
    typed->text = core_str_from_cstr(yes ? "true" : "false");
    typed->sound = field->kind == PRESSFIELDS_YES;
}

static bool read_picked_number(const pressfields_field *field, const json_value_t *one) {
    bool numeric = field->kind == PRESSFIELDS_NUMBER || field->kind == PRESSFIELDS_DECIMAL || field->kind == PRESSFIELDS_MONEY;
    return numeric && json_type(one) == JSON_STRING;
}

void pressfields_typed_of(const pressfields_field *field, const json_value_t *value, pressfields_typed *typed) {
    bool yes = false;
    const json_value_t *one = value;
    *typed = (pressfields_typed){.sound = true};
    if (json_type(value) == JSON_ARRAY && json_len(value) == 1) {
        one = json_at(value, 0);
        if (field->kind != PRESSFIELDS_CHOICE && !read_picked_number(field, one)) {
            typed->sound = false;
            return;
        }
    }
    if (pressfields_is_empty(value) || json_get_str(one, &typed->text)) return;
    if (json_get_bool(one, &yes)) read_yes(field, yes, typed);
    else if (json_type(one) == JSON_NUMBER) read_number(field, one, typed);
    else typed->sound = false;
}

static bool read_known(const pressfields *fields, const pressfields_given *given) {
    if (given->fields != NULL && json_type(given->fields) != JSON_OBJECT) return false;
    for (size_t index = 0; index < json_len(given->fields); index++) {
        const pressfields_field *field = pressfields_named(fields, json_key_at(given->fields, index));
        if (field == NULL || field->filled == PRESSFIELDS_SERVER || field->kind == PRESSFIELDS_NOT_HERE) return false;
        if (field->kind == PRESSFIELDS_ROWS && !pressfields_rows_known(field, json_at(given->fields, index))) return false;
    }
    return true;
}

void pressfields_row_say(form_sentence *said, uint32_t row, const char *lead) {
    core_buf_t text;
    core_buf_start(&text, said->text, sizeof said->text);
    core_buf_put_str(&text, core_str_from_cstr(lead));
    core_buf_put_u64(&text, (uint64_t)row + 1u);
    core_buf_put_char(&text, '.');
}

void pressfields_note_at(pressfields_faults *faults, pressfields_row_spot spot, const form_sentence *said) {
    if (faults->count >= PRESSFIELDS_FAULTS_MAX) {
        faults->more++;
        return;
    }
    form_sentence kept = said != NULL ? *said : (form_sentence){0};
    if (kept.text[0] == '\0') {
        if (spot.has_row) pressfields_row_say(&kept, spot.row, "This cannot stand in row ");
        else kept = READ_ANOTHER_KIND;
    }
    faults->rows[faults->count] = (pressfields_fault){.name = spot.field, .cell = spot.cell, .row = spot.row, .has_row = spot.has_row, .said = kept};
    faults->count++;
}

void pressfields_put_key(core_buf_t *arguments, core_str_t name, bool comma) {
    if (comma) core_buf_put_char(arguments, ',');
    core_buf_put_char(arguments, '"');
    core_buf_put_str(arguments, name);
    core_buf_put_str(arguments, core_str_from_cstr("\":"));
}

static bool read_one(const pressfields_field *field, const pressfields_given *given, const pressfields_put *put) {
    pressfields_typed typed;
    const json_value_t *value = json_obj_get(given->fields, field->name);
    pressfields_typed_of(field, value, &typed);
    *put->said = READ_ANOTHER_KIND;
    if (!typed.sound) return false;
    if (value == NULL && field->filled == PRESSFIELDS_THING) typed.text = given->thing;
    if (value == NULL && field->filled == PRESSFIELDS_SEEN) typed.text = given->seen;
    put->said->text[0] = '\0';
    form_rc found = typed.text.len == 0 && !field->required ? FORM_EMPTY : pressfields_value(field, typed.text, put);
    if (found == FORM_FAULT && put->said->text[0] == '\0') *put->said = READ_ANOTHER_KIND;
    return found != FORM_FAULT;
}

__attribute__((noinline)) static void read_single(const pressfields_field *field, const pressfields_given *given, core_buf_t *arguments,
                                                  pressfields_faults *faults) {
    core_buf_t trial;
    core_buf_t clean;
    json_writer_t writer;
    pressfields_work *work = &faults->work;
    core_buf_start(&trial, work->trial, sizeof work->trial);
    core_buf_start(&clean, work->clean, sizeof work->clean);
    json_w_start(&writer, &trial);
    const pressfields_put put = {.writer = &writer, .clean = &clean, .said = &work->said};
    if (!read_one(field, given, &put)) {
        pressfields_note_at(faults, (pressfields_row_spot){.field = field->name}, &work->said);
        return;
    }
    if (core_buf_len(&trial) == 0) return;
    pressfields_put_key(arguments, field->name, core_buf_len(arguments) > 1);
    core_buf_put_str(arguments, core_buf_str(&trial));
    if (!json_w_done(&writer)) core_buf_put(arguments, NULL, 1);
}

static void read_member(const pressfields_field *field, const pressfields_given *given, core_buf_t *arguments, pressfields_faults *faults) {
    if (field->kind == PRESSFIELDS_ROWS) pressfields_rows_read(field, given, arguments, faults);
    else read_single(field, given, arguments, faults);
}

pressfields_rc pressfields_read(const pressfields *fields, const pressfields_given *given, core_buf_t *arguments, pressfields_faults *faults) {
    memset(faults, 0, offsetof(pressfields_faults, work));
    core_buf_truncate(arguments, 0);
    if (!read_known(fields, given)) return PRESSFIELDS_STRANGE;
    core_buf_put_char(arguments, '{');
    for (uint32_t index = 0; index < fields->count && index < PRESSFIELDS_MAX; index++) {
        const pressfields_field *field = &fields->rows[index];
        if (field->filled == PRESSFIELDS_SERVER || field->kind == PRESSFIELDS_NOT_HERE) continue;
        read_member(field, given, arguments, faults);
    }
    core_buf_put_char(arguments, '}');
    if (faults->count > 0 || core_buf_overflow(arguments)) {
        core_buf_truncate(arguments, 0);
        return faults->count > 0 ? PRESSFIELDS_FAULTS : PRESSFIELDS_STRANGE;
    }
    return PRESSFIELDS_READ;
}
