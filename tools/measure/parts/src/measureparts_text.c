#include <string.h>

#include "lib/base/core/buf.h"
#include "tools/measure/parts/src/measureparts_internal.h"

enum { FIELDS = 7, HEX_SIGNS = 8, LINE_BYTES = 384 };
enum { FIELD_SCREEN, FIELD_SCREEN_NUMBER, FIELD_ELEMENT, FIELD_ELEMENT_NUMBER, FIELD_TYPE, FIELD_PRESSED, FIELD_FOLDER };

typedef struct text_change {
    const char *word;
    const char *new_type;
    const measureparts_list *list;
    uint32_t place;
    uint8_t reserved[4];
} text_change;

static const char list_head[] = "names 1\n";

static void put_number(core_buf_t *line, uint32_t number) {
    static const char signs[] = "0123456789abcdef";
    for (uint32_t index = 0; index < HEX_SIGNS; index++) core_buf_put_char(line, signs[(number >> (28 - 4 * index)) & 15]);
}

static void put_field(core_buf_t *line, const char *text, char end) {
    core_buf_put_str(line, core_str_from_cstr(text));
    core_buf_put_char(line, end);
}

static bool write_line(const measureparts_out *out, const core_buf_t *line) {
    return !core_buf_overflow(line) && out->write(out->context, core_buf_cstr(line), core_buf_len(line));
}

static bool write_row(const measureparts_list *list, const measureparts_row *row, const measureparts_out *out) {
    const measureparts_screen *screen = &list->screens[row->screen];
    char place[LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, place, sizeof place)) return false;
    put_field(&line, screen->name, '\t');
    put_number(&line, screen->number);
    core_buf_put_char(&line, '\t');
    put_field(&line, row->name, '\t');
    put_number(&line, row->number);
    core_buf_put_char(&line, '\t');
    put_field(&line, row->type, '\t');
    put_field(&line, row->pressed ? "yes" : "no", '\t');
    put_field(&line, screen->folder, '\n');
    return write_line(out, &line);
}

bool measureparts_write(const measureparts_list *list, const measureparts_out *out) {
    if (list->refusal_count != 0 || !out->write(out->context, list_head, sizeof list_head - 1)) return false;
    for (uint32_t place = 0; place < list->row_count; place++) {
        if (!write_row(list, &list->rows[list->order[place]], out)) return false;
    }
    return true;
}

static const char *why_words(measureparts_why why) {
    static const char *const words[] = {
        "fine", "a name is empty", "a name is longer than 48 signs", "a name has a digit",
        "a name has a blank or a sign outside of ASCII", "the type is no good name", "one element has two types",
        "one screen has two folders", "two screens have one number", "two elements have one number",
    };
    return words[why];
}

bool measureparts_write_refusals(const measureparts_list *list, const measureparts_out *out) {
    for (uint32_t index = 0; index < list->refusal_count; index++) {
        const measureparts_refusal *refusal = &list->refusals[index];
        char place[LINE_BYTES];
        core_buf_t line;
        if (!core_buf_init(&line, place, sizeof place)) return false;
        put_field(&line, "refused", '\t');
        put_field(&line, refusal->screen, '\t');
        put_field(&line, refusal->element, '\t');
        put_field(&line, refusal->other, '\t');
        put_field(&line, why_words(refusal->why), '\n');
        if (!write_line(out, &line)) return false;
    }
    return !list->more_refusals || out->write(out->context, "and more\n", 9);
}

static bool split_line(core_str_t line, core_str_t *fields) {
    core_str_t rest = line;
    for (uint32_t index = 0; index + 1 < FIELDS; index++) {
        if (!core_str_split_once(rest, core_str_from_cstr("\t"), &fields[index], &rest)) return false;
    }
    fields[FIELDS - 1] = rest;
    return true;
}

static bool number_ok(core_str_t name, core_str_t text) {
    char place[HEX_SIGNS + 1];
    core_buf_t number;
    if (!core_buf_init(&number, place, sizeof place)) return false;
    put_number(&number, measureparts_number(name));
    return core_str_eq(core_buf_str(&number), text);
}

static bool fields_ok(const core_str_t *fields) {
    bool pressed = core_str_eq(fields[FIELD_PRESSED], core_str_from_cstr("yes"));
    if (!pressed && !core_str_eq(fields[FIELD_PRESSED], core_str_from_cstr("no"))) return false;
    if (!number_ok(fields[FIELD_SCREEN], fields[FIELD_SCREEN_NUMBER])) return false;
    return number_ok(fields[FIELD_ELEMENT], fields[FIELD_ELEMENT_NUMBER]) && measureparts_folder_ok(fields[FIELD_FOLDER]);
}

static measureparts_fault take_line(measureparts_list *list, core_str_t line) {
    core_str_t fields[FIELDS];
    uint32_t place = list->row_count;
    measureparts_fault fault = MEASUREPARTS_GOOD;
    if (!split_line(line, fields) || !fields_ok(fields)) return MEASUREPARTS_E_FORM;
    measureparts_sight sight = {.screen = fields[FIELD_SCREEN], .folder = fields[FIELD_FOLDER], .element = fields[FIELD_ELEMENT]};
    sight.type = fields[FIELD_TYPE];
    sight.pressed = fields[FIELD_PRESSED].len == 3;
    fault = measureparts_take(list, &sight);
    if (fault != MEASUREPARTS_GOOD) return fault;
    if (list->refusal_count != 0 || list->row_count != place + 1) return MEASUREPARTS_E_FORM;
    return list->order[place] == place ? MEASUREPARTS_GOOD : MEASUREPARTS_E_FORM;
}

measureparts_answer measureparts_read_list(measureparts_list *list, core_str_t text) {
    measureparts_answer answer = {MEASUREPARTS_GOOD, 1};
    core_str_t line;
    core_str_t rest = text;
    if (!core_str_starts_with(text, core_str_from_cstr(list_head))) return (measureparts_answer){MEASUREPARTS_E_FORM, 1};
    rest.ptr += sizeof list_head - 1;
    rest.len -= sizeof list_head - 1;
    while (rest.len != 0) {
        answer.line++;
        answer.fault = MEASUREPARTS_E_FORM;
        if (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) answer.fault = take_line(list, line);
        if (answer.fault != MEASUREPARTS_GOOD) return answer;
    }
    return (measureparts_answer){MEASUREPARTS_GOOD, 0};
}

static bool write_change(const measureparts_out *out, const text_change *change) {
    const measureparts_row *row = &change->list->rows[change->list->order[change->place]];
    char place[LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, place, sizeof place)) return false;
    put_field(&line, change->word, '\t');
    put_field(&line, change->list->screens[row->screen].name, '\t');
    put_field(&line, row->name, '\t');
    put_field(&line, row->type, change->new_type == NULL ? '\n' : '\t');
    if (change->new_type != NULL) put_field(&line, change->new_type, '\n');
    return write_line(out, &line);
}

static bool write_step(const measureparts_out *out, const text_change *before, const text_change *after, int order) {
    text_change change = *before;
    if (order < 0) return write_change(out, before);
    if (order > 0) return write_change(out, after);
    change.word = "type";
    change.new_type = after->list->rows[after->list->order[after->place]].type;
    if (strcmp(before->list->rows[before->list->order[before->place]].type, change.new_type) == 0) return true;
    return write_change(out, &change);
}

static int which_first(const text_change *before, const text_change *after) {
    if (before->place == before->list->row_count) return 1;
    if (after->place == after->list->row_count) return -1;
    return measureparts_compare(before->list, before->place, after->list, after->place);
}

bool measureparts_write_changes(const measureparts_list *before, const measureparts_list *after, const measureparts_out *out) {
    text_change went = {.word = "went", .list = before};
    text_change came = {.word = "came", .list = after};
    while (went.place < before->row_count || came.place < after->row_count) {
        int order = which_first(&went, &came);
        if (!write_step(out, &went, &came, order)) return false;
        went.place += order <= 0;
        came.place += order >= 0;
    }
    return true;
}
