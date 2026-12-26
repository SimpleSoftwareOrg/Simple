#include <stdbool.h>
#include <stddef.h>

#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/src/itemup_internal.h"

const itembook_row *itemup_above(const itembook *book, const itembook_row *row) {
    return row->parent == 0 ? NULL : &book->rows[row->parent - 1u];
}

const itembook_row *itemup_root(const itembook *book, const itembook_row *row) {
    while (row->parent != 0) row = &book->rows[row->parent - 1u];
    return row;
}

const itembook_row *itemup_next(const itembook *book, const itembook_row *row, const itembook_row *branch) {
    if (row->first_child != 0) return &book->rows[row->first_child - 1u];
    while (row != branch && row->next_sibling == 0) row = &book->rows[row->parent - 1u];
    return row == branch ? NULL : &book->rows[row->next_sibling - 1u];
}

bool itemup_is_in(const itembook *book, const itembook_row *row, const itembook_row *branch) {
    while (row != NULL && row != branch) row = itemup_above(book, row);
    return row != NULL;
}

bool itemup_stops(const itemup_view *view, const itembook_row *row, const itembook_row *top) {
    if (itemup_is_in(view->book, row, view->item)) return true;
    return itemup_is_in(view->book, view->item, row) && itemup_is_in(view->book, row, top);
}
