#ifndef LIB_DS_ITEMUP_SRC_ITEMUP_INTERNAL_H
#define LIB_DS_ITEMUP_SRC_ITEMUP_INTERNAL_H

#include <stdbool.h>

#include "lib/ds/itemup/itemup.h"

typedef struct itemup_view {
    const itembook *book;
    const itemup_redesign *redesign;
    const itembook_row *item;
    const itembook_row *level;
    itemup_answer *answer;
} itemup_view;

__attribute__((warn_unused_result)) const itembook_row *itemup_above(const itembook *book, const itembook_row *row);
__attribute__((warn_unused_result)) const itembook_row *itemup_root(const itembook *book, const itembook_row *row);
__attribute__((warn_unused_result)) const itembook_row *itemup_next(const itembook *book, const itembook_row *row, const itembook_row *branch);
__attribute__((warn_unused_result)) bool itemup_is_in(const itembook *book, const itembook_row *row, const itembook_row *branch);
__attribute__((warn_unused_result)) bool itemup_stops(const itemup_view *view, const itembook_row *row, const itembook_row *top);
__attribute__((warn_unused_result)) bool itemup_begin(itemup_view *view, const itemup_trouble *trouble);
void itemup_add(itemup_answer *answer, const itembook_row *row, itemup_act act, bool waits);
void itemup_go_up(const itemup_view *view);
__attribute__((warn_unused_result)) bool itemup_is_sound(const itemup_redesign *redesign);
__attribute__((warn_unused_result)) bool itemup_is_gone(const itemup_view *view, const itembook_row *row);
__attribute__((warn_unused_result)) bool itemup_waits(const itemup_view *view, const itembook_row *row);
__attribute__((warn_unused_result)) bool itemup_touched(const itemup_view *view, const itembook_row *row);
__attribute__((warn_unused_result)) bool itemup_same_part(const itemup_view *view, const itembook_row *left, const itembook_row *right);
__attribute__((warn_unused_result)) bool itemup_is_changed(const itemup_agreed *agreed);

#endif
