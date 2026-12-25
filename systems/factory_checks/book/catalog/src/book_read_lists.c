#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/src/book_rules.h"

enum {
    OF_CHECKS = 1,
    OF_FIGURES = 2,
    OF_SLIPS = 4,
    OF_BACK = 8,
    OF_STAGE = 16,
    OF_LATEST = OF_CHECKS | OF_FIGURES | OF_STAGE,
    OF_ALL = OF_LATEST | OF_SLIPS | OF_BACK
};

typedef struct reason_rule {
    uint8_t lists;
    bool names_line;
} reason_rule;

static const uint8_t sorts[BOOK_LIST_STAGE + 1] = {
    [BOOK_LIST_CHECKS] = OF_CHECKS, [BOOK_LIST_FIGURES] = OF_FIGURES, [BOOK_LIST_SLIPS] = OF_SLIPS,
    [BOOK_LIST_BACK] = OF_BACK,     [BOOK_LIST_STAGE] = OF_STAGE,
};

static const reason_rule reasons[BOOK_REASON_TO_COME + 1] = {
    [BOOK_REASON_NOT_READABLE] = {OF_ALL, true},       [BOOK_REASON_NO_YES] = {OF_CHECKS, true},
    [BOOK_REASON_SMALLER] = {OF_FIGURES, true},        [BOOK_REASON_ORDER] = {OF_ALL, true},
    [BOOK_REASON_TOO_MANY_GONE] = {OF_CHECKS, false},  [BOOK_REASON_OLDER] = {OF_LATEST, false},
    [BOOK_REASON_OTHER_OPEN] = {OF_ALL, false},        [BOOK_REASON_NO_TEXT] = {OF_ALL, false},
    [BOOK_REASON_PROJECT] = {OF_ALL, false},           [BOOK_REASON_CORNER] = {OF_CHECKS, true},
    [BOOK_REASON_STAGE] = {OF_STAGE, false},           [BOOK_REASON_SERIES] = {OF_FIGURES, false},
    [BOOK_REASON_TO_COME] = {OF_ALL, false},
};

uint32_t book_part_lines(uint8_t what) {
    return what == BOOK_LIST_FIGURES ? BOOK_ROWS_MOST : BOOK_PART_LINES;
}

static bool sort_in(uint8_t what, uint8_t lists) {
    return what <= BOOK_LIST_STAGE && (sorts[what] & lists) != 0;
}

static bool commit_sound(const book_handed *handed) {
    if ((handed->commit_form != BOOK_COMMIT_NONE) != sort_in(handed->what, OF_CHECKS | OF_STAGE)) return false;
    if (handed->commit_form == BOOK_COMMIT_NONE) return !book_digest_set(handed->commit);
    return book_git_id_sound(handed->commit, handed->commit_form == BOOK_COMMIT_GIT);
}

static bool days_sound(const book_handed *handed) {
    bool counts = handed->what == BOOK_LIST_FIGURES;
    if ((handed->series != 0) != counts || (handed->first_day != 0) != counts) return false;
    return (handed->last_day != 0) == counts && handed->first_day <= handed->last_day;
}

bool book_handed_sound(const book_handed *handed) {
    bool has_person = handed->run != 0 || handed->person != 0;
    if (!book_digest_set(handed->list) || !sort_in(handed->what, OF_ALL)) return false;
    if ((handed->lines != 0) != (handed->bytes != 0) || handed->bytes < handed->lines) return false;
    return commit_sound(handed) && days_sound(handed) && (!has_person || handed->what == BOOK_LIST_BACK);
}

bool book_part_taken_sound(const book_part_taken *part) {
    uint32_t most = book_part_lines(part->what);
    if (!book_digest_set(part->list) || !sort_in(part->what, OF_ALL)) return false;
    if (part->part == 0 || part->part > part->parts || part->lines == 0 || part->lines > most) return false;
    return part->first == (part->part - 1u) * most + 1 && (part->part == part->parts || part->lines == most);
}

static bool refusal_sound(const book_list_answered *answered) {
    if (answered->reason > BOOK_REASON_TO_COME) return false;
    const reason_rule *rule = &reasons[answered->reason];
    if (!sort_in(answered->what, rule->lists) || (answered->bad_line != 0) != rule->names_line) return false;
    if (answered->bad_line > answered->lines || answered->left_out != 0) return false;
    return answered->reason == BOOK_REASON_NO_TEXT || (answered->taken == 0 && answered->gone == 0);
}

static bool taken_sound(const book_list_answered *answered) {
    if (sort_in(answered->what, OF_CHECKS | OF_STAGE)) return answered->left_out == 0;
    return answered->left_out == answered->lines - answered->taken;
}

static bool same_sound(const book_list_answered *answered) {
    if (!sort_in(answered->what, OF_LATEST)) return false;
    return answered->taken == 0 && answered->left_out == 0 && answered->gone == 0;
}

static bool counts_fit(const book_list_answered *answered) {
    return answered->taken <= answered->lines && (answered->gone == 0 || answered->what == BOOK_LIST_CHECKS);
}

bool book_list_answered_sound(const book_list_answered *answered) {
    if (!book_digest_set(answered->list) || !sort_in(answered->what, OF_ALL)) return false;
    if (!counts_fit(answered)) return false;
    if (answered->result == BOOK_LIST_REFUSED) return refusal_sound(answered);
    if (answered->reason != BOOK_REASON_NONE || answered->bad_line != 0) return false;
    if (answered->result == BOOK_LIST_SAME) return same_sound(answered);
    return answered->result == BOOK_LIST_TAKEN && taken_sound(answered);
}
