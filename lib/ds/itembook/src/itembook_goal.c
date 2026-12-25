#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

static bool is_open_goal(const itembook *book, uint32_t slot) {
    if (itembook_check_open(book, slot) != ITEMBOOK_APPLIED) return false;
    return book->rows[slot].item.kind == ITEMBOOK_GOAL && book->rows[slot].parked == 0;
}

static void park(const itembook *book, uint32_t slot) {
    book->rows[slot].parked = 1;
    book->state->goals--;
}

itembook_rc itembook_check_goal(const itembook *book, const itembook_key *parks) {
    uint32_t most = book->goals == 0 ? ITEMBOOK_GOALS_USUAL : book->goals;
    uint32_t after = book->state->goals + (parks->seq == 0 ? 1u : 0u);
    if (parks->seq != 0 && !is_open_goal(book, itembook_slot_of(book, parks))) return ITEMBOOK_NO_SUCH_GOAL;
    return after > most ? ITEMBOOK_GOALS_FULL : ITEMBOOK_APPLIED;
}

void itembook_count_goal(const itembook *book, const itembook_key *parks) {
    book->state->goals++;
    if (parks->seq != 0) park(book, itembook_slot_of(book, parks));
}

itembook_rc itembook_goal_parked(const itembook *book, const itembook_key *goal) {
    uint32_t slot = itembook_slot_of(book, goal);
    itembook_rc rc = itembook_check_open(book, slot);
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (!is_open_goal(book, slot)) return ITEMBOOK_NO_SUCH_GOAL;
    park(book, slot);
    return ITEMBOOK_APPLIED;
}

itembook_rc itembook_goal_resumed(const itembook *book, const itembook_key *goal, const itembook_key *parks) {
    uint32_t slot = itembook_slot_of(book, goal);
    itembook_rc rc = itembook_check_open(book, slot);
    itembook_row *row;
    if (rc != ITEMBOOK_APPLIED) return rc;
    row = &book->rows[slot];
    if (row->item.kind != ITEMBOOK_GOAL || row->parked == 0) return ITEMBOOK_NO_SUCH_GOAL;
    rc = itembook_check_goal(book, parks);
    if (rc != ITEMBOOK_APPLIED) return rc;
    row->parked = 0;
    itembook_count_goal(book, parks);
    return ITEMBOOK_APPLIED;
}
