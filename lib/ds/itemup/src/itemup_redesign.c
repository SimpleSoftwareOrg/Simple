#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/src/itemup_internal.h"

static bool is_helped(const itemup_view *view) {
    if (view->redesign->other_change) return true;
    for (const itembook_row *row = view->item; row != NULL; row = itemup_next(view->book, row, view->item)) {
        if (itemup_touched(view, row)) return true;
    }
    return false;
}

static const itembook_row *lowest_helped(const itemup_view *view) {
    const itembook_row *row = view->item;
    if (is_helped(view)) return row;
    do {
        row = itemup_above(view->book, row);
    } while (row != view->level && !itemup_touched(view, row));
    return row;
}

static bool is_finished(const itembook_row *row) {
    return row->how == ITEMBOOK_DONE || row->how == ITEMBOOK_APPROVED || row->how == ITEMBOOK_ALREADY_DONE;
}

static bool takes_change(const itemup_view *view, const itembook_row *row, bool earlier) {
    if (row->how == ITEMBOOK_OPEN) return !itemup_is_gone(view, row);
    return earlier && is_finished(row);
}

static bool other_takes_it(const itemup_view *view, const itembook_row *finished) {
    const itembook_row *root = itemup_root(view->book, finished);
    bool earlier = true;
    for (const itembook_row *row = root; row != NULL; row = itemup_next(view->book, row, root)) {
        if (row == finished) earlier = false;
        if (row == finished || !itemup_same_part(view, row, finished) || !itemup_touched(view, row)) continue;
        if (takes_change(view, row, earlier)) return true;
    }
    return false;
}

static itemup_act act_of_closed(const itemup_view *view, const itembook_row *row) {
    if (!is_finished(row) || !itemup_touched(view, row)) return ITEMUP_NOTHING;
    return other_takes_it(view, row) ? ITEMUP_NOTHING : ITEMUP_GETS_REPAIR;
}

static itemup_act act_of_stopped(const itemup_view *view, const itembook_row *row, const itembook_row *lowest) {
    if (lowest == view->item || !itemup_stops(view, row, lowest)) return ITEMUP_NOTHING;
    return row == lowest ? ITEMUP_DESIGNS_AGAIN : ITEMUP_PAUSES;
}

static itemup_act act_of_open(const itemup_view *view, const itembook_row *row, const itembook_row *lowest) {
    itemup_act stopped = act_of_stopped(view, row, lowest);
    if (row == view->level) return itemup_waits(view, row) ? ITEMUP_GOES_ON : ITEMUP_NOTHING;
    if (itemup_is_gone(view, row)) return ITEMUP_IS_GONE;
    if (stopped != ITEMUP_NOTHING) return stopped;
    if (row == view->item || itemup_touched(view, row)) return ITEMUP_CHECKS_AGAIN;
    return itemup_stops(view, row, view->level) ? ITEMUP_GOES_ON : ITEMUP_NOTHING;
}

static void tell_tree(const itemup_view *view, const itembook_row *lowest) {
    const itembook_row *root = itemup_root(view->book, view->item);
    for (const itembook_row *row = root; row != NULL; row = itemup_next(view->book, row, root)) {
        itemup_act act = row->how == ITEMBOOK_OPEN ? act_of_open(view, row, lowest) : act_of_closed(view, row);
        if (act != ITEMUP_NOTHING) itemup_add(view->answer, row, act, itemup_waits(view, row));
    }
}

static void ask_persons(const itemup_redesign *redesign, itemup_answer *answer) {
    for (uint32_t index = 0; index < redesign->agreed_count; index++) {
        const itemup_agreed *agreed = &redesign->agreed[index];
        if (agreed->person == 0 || !itemup_is_changed(agreed)) continue;
        answer->questions[answer->question_count] = index;
        answer->question_count++;
    }
}

static itemup_word check(itemup_view *view) {
    const itemup_redesign *redesign = view->redesign;
    const itembook_key *level = &redesign->trouble.level;
    view->level = level->seq == 0 ? NULL : itembook_find(view->book, level);
    if (view->level == NULL || view->level == view->item || !itemup_is_in(view->book, view->item, view->level)) return ITEMUP_NOT_ABOVE;
    if (!itemup_is_sound(redesign)) return ITEMUP_WRONG_DESIGN;
    if (!designfit_changed(redesign->before, redesign->after, &view->answer->parts)) return ITEMUP_WRONG_DESIGN;
    return itemup_is_gone(view, view->level) ? ITEMUP_WRONG_DESIGN : ITEMUP_SETTLED;
}

void itemup_redesigned(const itembook *book, const itemup_redesign *redesign, itemup_answer *answer) {
    itemup_view view = {.book = book, .redesign = redesign, .answer = answer};
    const itembook_row *lowest;
    if (!itemup_begin(&view, &redesign->trouble)) return;
    answer->word = check(&view);
    if (answer->word != ITEMUP_SETTLED) return;
    lowest = lowest_helped(&view);
    if (lowest == view.level) {
        itemup_go_up(&view);
        return;
    }
    if (lowest != view.item) answer->word = ITEMUP_COMES_DOWN;
    answer->trouble.level = lowest->item.key;
    tell_tree(&view, lowest);
    ask_persons(redesign, answer);
}
