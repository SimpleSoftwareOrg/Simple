#include <stddef.h>

#include "lib/view/pageaddress/src/pageaddress_internal.h"

static const char *const reserved_trees[] = {"ui", "cdn-cgi", "app", "pic"};
static const char *const reserved_words[] = {"look", "press", "text", "receipt", "pic-ok"};

static bool fixed_byte_fits(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '_' || byte == '-';
}

static bool fixed_word_fits(core_str_t word) {
    for (size_t index = 0; index < word.len; index++) {
        if (!fixed_byte_fits((unsigned char)word.ptr[index])) return false;
    }
    return word.len > 0;
}

static bool pattern_fits(core_str_t pattern) {
    core_str_t rest = pattern;
    uint16_t values = 0;
    if (pattern.len == 1) return pattern.ptr[0] == '/';
    while (rest.len > 0) {
        pageaddress_step step;
        if (!pageaddress_pattern_step(&rest, &step)) return false;
        if (step.fixed && !fixed_word_fits(step.word)) return false;
        if (!step.fixed) values++;
    }
    return pattern.len > 1 && values <= PAGEADDRESS_VALUES_MAX;
}

static bool address_word_in(core_str_t word, const char *const *list, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(word, core_str_from_cstr(list[index]))) return true;
    }
    return false;
}

static bool pattern_reserved(core_str_t pattern) {
    core_str_t rest = pattern;
    pageaddress_step step;
    if (pattern.len == 1) return false;
    if (!pageaddress_pattern_step(&rest, &step) || !step.fixed) return true;
    if (rest.len > 0) return address_word_in(step.word, reserved_trees, sizeof reserved_trees / sizeof reserved_trees[0]);
    return address_word_in(step.word, reserved_words, sizeof reserved_words / sizeof reserved_words[0]);
}

static size_t pattern_longest(core_str_t pattern) {
    core_str_t rest = pattern;
    size_t bytes = 0;
    if (pattern.len == 1) return 1;
    while (rest.len > 0) {
        pageaddress_step step;
        if (!pageaddress_pattern_step(&rest, &step)) return SIZE_MAX;
        bytes += 1;
        bytes += step.fixed ? step.word.len : pageaddress_kind_longest(step.kind);
    }
    return bytes;
}

static bool steps_meet(const pageaddress_step *one, const pageaddress_step *other) {
    if (one->fixed && other->fixed) return core_str_eq(one->word, other->word);
    if (one->fixed) return pageaddress_kind_accepts(other->kind, one->word);
    if (other->fixed) return pageaddress_kind_accepts(one->kind, other->word);
    return pageaddress_kinds_overlap(one->kind, other->kind);
}

static bool steps_compare(core_str_t *first, core_str_t *second, pageaddress_step *one, pageaddress_step *other) {
    if (!pageaddress_pattern_step(first, one) || !pageaddress_pattern_step(second, other)) return false;
    return steps_meet(one, other);
}

static bool patterns_clash(core_str_t first, core_str_t second) {
    bool first_wins = false;
    bool second_wins = false;
    while (first.len > 0 && second.len > 0) {
        pageaddress_step one;
        pageaddress_step other;
        if (!steps_compare(&first, &second, &one, &other)) return false;
        first_wins = first_wins || (one.fixed && !other.fixed);
        second_wins = second_wins || (other.fixed && !one.fixed);
    }
    return first.len == 0 && second.len == 0 && first_wins == second_wins;
}

static bool row_complete(const pageaddress_row *row) {
    uint32_t all_takes = ((1U << PAGEADDRESS_SPAN) - 1U) << PAGEADDRESS_AFTER;
    bool texts = row->name != NULL && row->pattern != NULL && row->title != NULL && row->thing != NULL;
    return texts && row->name[0] != '\0' && (row->takes & ~all_takes) == 0;
}

static const pageaddress_row *parent_row(const pageaddress_row *rows, uint16_t count, const char *parent) {
    for (uint16_t index = 0; index < count; index++) {
        if (rows[index].name != NULL && core_str_eq(core_str_from_cstr(rows[index].name), core_str_from_cstr(parent))) return &rows[index];
    }
    return NULL;
}

static pageaddress_fault parent_fault(const pageaddress_row *rows, uint16_t count, const pageaddress_row *row) {
    const pageaddress_row *current = row;
    if (row->parent != NULL && parent_row(rows, count, row->parent) == NULL) return PAGEADDRESS_NO_PARENT;
    for (uint16_t step = 0; step < count; step++) {
        if (current == NULL || current->parent == NULL) return PAGEADDRESS_SOUND;
        current = parent_row(rows, count, current->parent);
        if (current == row) return PAGEADDRESS_CIRCLE;
    }
    return PAGEADDRESS_SOUND;
}

static pageaddress_fault row_alone(const pageaddress_row *row) {
    if (!row_complete(row)) return PAGEADDRESS_BAD_ROW;
    core_str_t pattern = core_str_from_cstr(row->pattern);
    if (pattern.len == 0 || !pattern_fits(pattern)) return PAGEADDRESS_BAD_PATTERN;
    if (pattern_reserved(pattern)) return PAGEADDRESS_RESERVED;
    return pattern_longest(pattern) > PAGEADDRESS_TEXT_BYTES ? PAGEADDRESS_TOO_LONG : PAGEADDRESS_SOUND;
}

static pageaddress_fault row_among(const pageaddress_row *rows, uint16_t index) {
    core_str_t pattern = core_str_from_cstr(rows[index].pattern);
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        core_str_t other = core_str_from_cstr(rows[earlier].pattern);
        if (core_str_eq(core_str_from_cstr(rows[index].name), core_str_from_cstr(rows[earlier].name))) return PAGEADDRESS_BAD_ROW;
        if (patterns_clash(pattern, other)) return PAGEADDRESS_AMBIGUOUS;
    }
    return PAGEADDRESS_SOUND;
}

static pageaddress_fault row_fault(const pageaddress_row *rows, uint16_t count, uint16_t index) {
    pageaddress_fault fault = row_alone(&rows[index]);
    if (fault != PAGEADDRESS_SOUND) return fault;
    fault = row_among(rows, index);
    if (fault != PAGEADDRESS_SOUND) return fault;
    return parent_fault(rows, count, &rows[index]);
}

pageaddress_fault pageaddress_sound(const pageaddress_row *rows, uint16_t count, uint16_t *bad_row) {
    *bad_row = 0;
    if (count == 0 || count > PAGEADDRESS_ROWS_MAX) return PAGEADDRESS_BAD_ROW;
    for (uint16_t index = 0; index < count; index++) {
        pageaddress_fault fault = row_fault(rows, count, index);
        if (fault != PAGEADDRESS_SOUND) {
            *bad_row = index;
            return fault;
        }
    }
    return PAGEADDRESS_SOUND;
}
