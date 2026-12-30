#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/src/book_rules.h"

bool book_group_protected(uint8_t group) {
    return group != BOOK_GROUP_NONE;
}

static bool removal_sound(const book_known *known) {
    return known->yes != 0 && book_digest_set(known->proof);
}

uint8_t book_state_listed(const book_known *known) {
    if (known->state == BOOK_TRIAL) return BOOK_TRIAL;
    return known->state == BOOK_REMOVED && removal_sound(known) ? BOOK_REMOVED : BOOK_ALWAYS;
}

bool book_known_sound(const book_known *known, ev_bytes name) {
    if (known->check == 0 || !book_yes_fits(known->yes, known->yes_form)) return false;
    if (name.len == 0 || name.len != known->name_bytes) return false;
    return known->state == BOOK_REMOVED ? removal_sound(known) : !book_digest_set(known->proof);
}

static bool row_sound(const book_counted_row *row) {
    book_sums sums = {.wait_ms = row->wait_ms,
                      .cpu_ms = row->cpu_ms,
                      .ended = (uint64_t)row->catches + row->false_alarms + row->unsteady + row->given_up,
                      .wait_timed = row->wait_timed,
                      .cpu_timed = row->cpu_timed,
                      .runs = row->runs,
                      .reds = row->reds,
                      .began = row->began};
    if (row->check == 0 || !book_sums_sound(&sums)) return false;
    return (row->last != 0) == (row->runs != 0) && row->began <= row->last;
}

static bool row_follows(const book_counted_row *before, const book_counted_row *row) {
    if (before->check != row->check) return before->check < row->check;
    if (before->corner != row->corner) return before->corner < row->corner;
    return before->version < row->version;
}

bool book_counted_sound(const book_counted *counted, ev_bytes rows) {
    book_counted_row before = {0};
    if (counted->rows == 0 || rows.len != counted->rows * sizeof(book_counted_row)) return false;
    if (counted->first_day > counted->last_day || counted->part > counted->parts) return false;
    for (size_t place = 0; place < rows.len; place += sizeof(book_counted_row)) {
        book_counted_row row;
        memcpy(&row, rows.bytes + place, sizeof row);
        if (!row_sound(&row) || !row_follows(&before, &row)) return false;
        before = row;
    }
    return true;
}

bool book_missed_sound(const book_missed *missed) {
    return missed->check != 0 && book_git_id_sound(missed->tree, missed->tree_form == BOOK_TREE_GIT);
}

bool book_corner_sound(const book_corner *corner, ev_bytes path) {
    if (path.len == 0 || path.len != corner->path_bytes) return false;
    bool is_whole = path.len == 1 && path.bytes[0] == '.';
    return is_whole == (corner->corner == BOOK_WHOLE_TREE);
}

bool book_gone_sound(const book_gone *gone, ev_bytes rows) {
    if (gone->rows == 0 || rows.len != gone->rows * sizeof(book_gone_row)) return false;
    for (size_t place = 0; place < rows.len; place += sizeof(book_gone_row)) {
        book_gone_row row;
        memcpy(&row, rows.bytes + place, sizeof row);
        if (row.check == 0) return false;
    }
    return book_yes_fits(gone->yes, gone->yes_form);
}
