#include <string.h>

#include "tools/lake/tickets/src/laketickets_internal.h"

static void set_tie_state(const laketickets_book *book, laketickets_tie *tie) {
    tie->row = tie->project == UINT32_MAX ? UINT32_MAX : laketickets_find(book, tie->project, tie->number);
    if (tie->project == UINT32_MAX) {
        tie->state = LAKETICKETS_NOT_GIVEN;
    } else if (tie->row != UINT32_MAX) {
        tie->state = LAKETICKETS_OPEN;
    } else {
        tie->state = laketickets_is_closed(book, tie->project, tie->number) ? LAKETICKETS_CLOSED : LAKETICKETS_MISSING;
    }
}

static void mark_states(laketickets_book *book) {
    for (uint32_t index = 0; index < book->row_count; index++) {
        laketickets_row *row = &book->rows[index];
        for (uint32_t pos = 0; pos < row->tie_count; pos++) set_tie_state(book, &book->ties[row->first_tie + pos]);
        if (row->has_parent) set_tie_state(book, &row->parent);
    }
}

static void mark_twice(laketickets_book *book) {
    for (uint32_t index = 1; index < book->row_count; index++) {
        laketickets_row *left = &book->rows[index - 1];
        laketickets_row *right = &book->rows[index];
        if (right->number != 0 && left->project == right->project && left->number == right->number) {
            left->look |= LAKETICKETS_TWICE;
            right->look |= LAKETICKETS_TWICE;
        }
    }
    for (uint32_t index = 0; index < book->row_count; index++) {
        laketickets_row *row = &book->rows[index];
        if (row->number != 0 && laketickets_is_closed(book, row->project, row->number)) row->look |= LAKETICKETS_TWICE;
    }
}

static void mark_children(laketickets_book *book) {
    for (uint32_t index = 0; index < book->row_count; index++) {
        const laketickets_row *row = &book->rows[index];
        for (uint32_t pos = 0; pos < row->tie_count; pos++) {
            const laketickets_tie *tie = &book->ties[row->first_tie + pos];
            laketickets_row *child;
            if (!tie->is_child || tie->row == UINT32_MAX || tie->row == index) continue;
            child = &book->rows[tie->row];
            if (!child->has_parent) {
                child->has_parent = true;
                child->is_listed = true;
                child->parent = (laketickets_tie){row->project, row->number, index, LAKETICKETS_OPEN, false};
            } else if (child->is_listed && (child->parent.project != row->project || child->parent.number != row->number)) {
                child->look |= LAKETICKETS_TWO_PARENTS;
            }
        }
    }
}

static bool starts_epic(const laketickets_row *row) {
    return row->title_length >= 5 && laketickets_same_lower((core_str_t){row->title, 5}, (core_str_t){"epic:", 5});
}

static void mark_main(laketickets_book *book) {
    for (uint32_t index = 0; index < book->row_count; index++) {
        laketickets_row *row = &book->rows[index];
        if (starts_epic(row)) row->is_main = true;
        for (uint32_t pos = 0; pos < row->tie_count; pos++) {
            if (book->ties[row->first_tie + pos].is_child) row->is_main = true;
        }
        if (row->has_parent && row->parent.row != UINT32_MAX) book->rows[row->parent.row].is_main = true;
    }
}

void laketickets_finish(laketickets_book *book) {
    if (book == NULL) return;
    mark_states(book);
    mark_twice(book);
    mark_children(book);
    mark_main(book);
    memset(book->seen, 0, book->row_count * sizeof book->seen[0]);
    for (uint32_t index = 0; index < book->row_count; index++) {
        laketickets_find_ring(book, index);
        laketickets_find_parent_ring(book, index);
        laketickets_judge(book, &book->rows[index]);
    }
}
