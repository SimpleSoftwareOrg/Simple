#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "tools/landwatch/src/landwatch_internal.h"

enum { ANSWER_FIELDS = 4, REASON_FIELDS = 3, FIELDS_MOST = ANSWER_FIELDS };
enum { TREE_BYTES = 44, FIRST_PRINTED = 0x20, DELETE_BYTE = 0x7f };

typedef struct landwatch_into {
    landwatch *watch;
    landwatch_side side;
} landwatch_into;

typedef struct landwatch_form {
    uint32_t fields;
    landwatch_fault (*take)(const landwatch_into *into, const core_str_t *fields);
} landwatch_form;

static const char *const answer_words[LANDWATCH_RED] = {"none", "green", "red"};
static const char *const reason_words[LANDWATCH_OUR_FAULT] = {"unsteady", "their machine", "our machine", "check is not asked here", "our fault"};

static bool split(core_str_t line, core_str_t *fields, uint32_t count) {
    core_str_t tab = core_str_from_cstr("\t");
    for (uint32_t index = 0; index + 1u < count; index++) {
        if (!core_str_split_once(line, tab, &fields[index], &line)) return false;
    }
    fields[count - 1u] = line;
    return core_str_find(line, tab) == CORE_NPOS;
}

static landwatch_refusal read_lines(core_str_t rest, const landwatch_form *form, const landwatch_into *into) {
    core_str_t fields[FIELDS_MOST];
    core_str_t line;
    landwatch_refusal refusal = {LANDWATCH_GOOD, 0};
    while (rest.len > 0) {
        refusal.line++;
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) return (landwatch_refusal){LANDWATCH_CUT, refusal.line};
        refusal.fault = split(line, fields, form->fields) ? form->take(into, fields) : LANDWATCH_BAD_FIELDS;
        if (refusal.fault != LANDWATCH_GOOD) return refusal;
    }
    return (landwatch_refusal){LANDWATCH_GOOD, 0};
}

static bool is_tree(core_str_t field) {
    size_t place = 4;
    if (field.len != TREE_BYTES || !core_str_starts_with(field, core_str_from_cstr("git:"))) return false;
    while (place < field.len && ((field.ptr[place] >= '0' && field.ptr[place] <= '9') || (field.ptr[place] >= 'a' && field.ptr[place] <= 'f'))) place++;
    return place == field.len;
}

static bool is_plain(core_str_t text, size_t most) {
    for (size_t place = 0; place < text.len; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        if (byte < FIRST_PRINTED || byte == DELETE_BYTE) return false;
    }
    return text.len > 0 && text.len <= most;
}

static bool number_of(core_str_t field, uint64_t most, uint64_t *number) {
    if (field.len > 1 && field.ptr[0] == '0') return false;
    return core_parse_u64(field, number) && *number <= most;
}

static uint32_t word_of(core_str_t text, const char *const *words, uint32_t count) {
    uint32_t index = 0;
    while (index < count && !core_str_eq(text, core_str_from_cstr(words[index]))) index++;
    return index == count ? 0 : index + 1u;
}

static landwatch_fault take_answer(const landwatch_into *into, const core_str_t *fields) {
    uint32_t said = word_of(fields[1], answer_words, LANDWATCH_RED);
    bool dash = core_str_eq(fields[3], core_str_from_cstr("-"));
    uint64_t seconds = 0;
    landwatch_row *row;
    if (!is_tree(fields[0])) return LANDWATCH_BAD_TREE;
    if (said == 0) return LANDWATCH_BAD_WORD;
    if (!number_of(fields[2], UINT32_MAX, &seconds)) return LANDWATCH_BAD_SECONDS;
    if (dash == (said == LANDWATCH_RED) || !is_plain(fields[3], LANDWATCH_CHECK_MOST)) return LANDWATCH_BAD_CHECK;
    row = landwatch_find_or_add(into->watch, fields[0]);
    if (row == NULL) return LANDWATCH_TOO_MANY;
    if (row->answers[into->side].said != LANDWATCH_NOT_TOLD) return LANDWATCH_TWICE;
    row->answers[into->side] = (landwatch_answer){fields[3], seconds & UINT32_MAX, said};
    return LANDWATCH_GOOD;
}

static landwatch_fault take_reason(const landwatch_into *into, const core_str_t *fields) {
    uint32_t reason = word_of(fields[1], reason_words, LANDWATCH_OUR_FAULT);
    landwatch_row *row;
    if (!is_tree(fields[0])) return LANDWATCH_BAD_TREE;
    if (reason == 0) return LANDWATCH_BAD_WORD;
    if (!is_plain(fields[2], LANDWATCH_SENTENCE_MOST)) return LANDWATCH_BAD_SENTENCE;
    row = landwatch_find(into->watch, fields[0]);
    into->watch->idle += row == NULL ? 1u : 0u;
    if (row == NULL) return LANDWATCH_GOOD;
    if (row->reason != LANDWATCH_NO_REASON) return LANDWATCH_TWICE;
    row->reason = reason;
    row->sentence = fields[2];
    return LANDWATCH_GOOD;
}

landwatch_refusal landwatch_read_answers(landwatch *watch, landwatch_side side, core_str_t text) {
    static const landwatch_form form = {ANSWER_FIELDS, take_answer};
    landwatch_into into = {watch, side};
    return read_lines(text, &form, &into);
}

landwatch_refusal landwatch_read_reasons(landwatch *watch, core_str_t text) {
    static const landwatch_form form = {REASON_FIELDS, take_reason};
    landwatch_into into = {watch, LANDWATCH_HERE};
    return read_lines(text, &form, &into);
}
