#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/moveover/moveover.h"
#include "lib/ds/moveover/src/moveover_internal.h"

bool moveover_is_part(moveover_part part) {
    return part >= MOVEOVER_RUNS && part <= MOVEOVER_CODE;
}

static moveover_part first_waiting(const moveover *book, moveover_part part) {
    for (moveover_part before = MOVEOVER_RUNS; before < part; before++) {
        if (book->rows[before - 1u].who == MOVEOVER_OLD_WAY) return before;
    }
    return MOVEOVER_NO_PART;
}

static bool is_current(const moveover_row *row, uint32_t today) {
    return today - row->newest_day <= 1u;
}

static bool has_enough(const moveover_view *view) {
    return view->quiet_days >= view->quiet_days_wanted && view->compared >= view->compared_wanted;
}

moveover_view moveover_look(const moveover *book, moveover_part part, uint32_t today) {
    moveover_view view = {.part = MOVEOVER_NO_PART};
    const moveover_row *row;
    if (!moveover_is_part(part)) return view;
    row = &book->rows[part - 1u];
    view.part = part;
    view.waits_for = first_waiting(book, part);
    view.quiet_days = is_current(row, today) ? row->quiet_days : 0;
    view.quiet_days_wanted = MOVEOVER_QUIET_DAYS;
    view.compared = row->compared;
    view.compared_wanted = part == MOVEOVER_LANDING ? MOVEOVER_LANDING_CASES : 0;
    view.moved = row->who == MOVEOVER_NEW_WAY;
    view.may_move = !view.moved && view.waits_for == MOVEOVER_NO_PART && has_enough(&view);
    return view;
}

moveover_pen moveover_writer(const moveover *book, moveover_part part) {
    if (!moveover_is_part(part)) return (moveover_pen){.who = MOVEOVER_NOBODY};
    return (moveover_pen){.who = book->rows[part - 1u].who, .number = book->rows[part - 1u].number};
}

bool moveover_may_write(const moveover *book, moveover_part part, const moveover_pen *pen) {
    const moveover_row *row;
    if (!moveover_is_part(part)) return false;
    row = &book->rows[part - 1u];
    return row->who == pen->who && row->number == pen->number;
}
