#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

typedef struct place {
    uint32_t parent;
    uint32_t root;
    uint32_t level;
} place;

static place place_below(const itembook *book, const itembook_key *parent) {
    place found = {.parent = ITEMBOOK_NONE, .root = ITEMBOOK_NONE};
    if (parent->seq == 0) return found;
    found.parent = itembook_slot_of(book, parent);
    if (found.parent == ITEMBOOK_NONE) return found;
    found.root = found.parent;
    for (found.level = 1; book->rows[found.root].parent != 0; found.level++) found.root = book->rows[found.root].parent - 1u;
    return found;
}

static itembook_rc check_values(const itembook_item *fact) {
    if (fact->key.seq == 0) return ITEMBOOK_NO_KEY;
    if (fact->kind < ITEMBOOK_WISH || fact->kind > ITEMBOOK_FAILED_TEST) return ITEMBOOK_UNKNOWN_VALUE;
    if (fact->origin < ITEMBOOK_OWNER || fact->origin > ITEMBOOK_FOREIGN) return ITEMBOOK_UNKNOWN_VALUE;
    if (fact->sight > ITEMBOOK_PUBLIC) return ITEMBOOK_UNKNOWN_VALUE;
    return fact->title_length > ITEMBOOK_TITLE_BYTES ? ITEMBOOK_TITLE_TOO_LONG : ITEMBOOK_APPLIED;
}

static itembook_rc check_parent(const itembook *book, const itembook_item *fact, const place *where) {
    if (fact->parent.seq == 0) return ITEMBOOK_APPLIED;
    if (where->parent == ITEMBOOK_NONE) return ITEMBOOK_NO_SUCH_PARENT;
    return book->rows[where->parent].how == ITEMBOOK_OPEN ? ITEMBOOK_APPLIED : ITEMBOOK_PARENT_CLOSED;
}

static itembook_rc check_tree(const itembook *book, const place *where) {
    if (where->parent == ITEMBOOK_NONE) return ITEMBOOK_APPLIED;
    if (where->level == ITEMBOOK_LEVELS_MOST) return ITEMBOOK_TOO_DEEP;
    if (book->rows[where->parent].children == ITEMBOOK_CHILDREN_MOST) return ITEMBOOK_CHILDREN_FULL;
    return book->rows[where->root].below == ITEMBOOK_BELOW_MOST ? ITEMBOOK_TREE_FULL : ITEMBOOK_APPLIED;
}

static uint32_t free_slot(const itembook *book) {
    uint32_t end = book->capacity < ITEMBOOK_ROWS_MOST ? book->capacity : ITEMBOOK_ROWS_MOST;
    uint32_t slot = book->state->first_free;
    while (slot < end && book->rows[slot].item.key.seq != 0) slot++;
    return slot < end ? slot : ITEMBOOK_NONE;
}

static void join_tree(const itembook *book, uint32_t slot, const place *where) {
    itembook_row *row = &book->rows[slot];
    itembook_row *parent = &book->rows[where->parent];
    if (parent->item.sight == ITEMBOOK_PRIVATE) row->item.sight = ITEMBOOK_PRIVATE;
    row->parent = where->parent + 1u;
    row->next_sibling = parent->first_child;
    parent->first_child = slot + 1u;
    parent->children++;
    parent->open_children++;
    book->rows[where->root].below++;
}

static void enter(const itembook *book, const itembook_item *fact, const place *where, uint32_t slot) {
    itembook_row *row = &book->rows[slot];
    memset(row, 0, sizeof *row);
    row->item = *fact;
    itembook_no_limit(row);
    itembook_end_title(&row->item);
    row->item.reserved = 0;
    if (where->parent != ITEMBOOK_NONE) join_tree(book, slot, where);
    itembook_list_key(book, slot);
    itembook_list_cause(book, slot);
    book->state->first_free = slot + 1u;
    book->state->open++;
}

static itembook_rc check_fact(const itembook *book, const itembook_item *fact, const place *where) {
    itembook_rc rc = check_values(fact);
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (itembook_slot_of(book, &fact->key) != ITEMBOOK_NONE) return ITEMBOOK_KEY_USED;
    return check_parent(book, fact, where);
}

static itembook_rc check_room(const itembook *book, const place *where, uint32_t slot) {
    itembook_rc rc = check_tree(book, where);
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (book->state->open == ITEMBOOK_OPEN_MOST) return ITEMBOOK_OPEN_FULL;
    return slot == ITEMBOOK_NONE ? ITEMBOOK_ROWS_FULL : ITEMBOOK_APPLIED;
}

static itembook_rc check_kind(const itembook *book, const itembook_item *fact, const itembook_key *parks) {
    if (fact->kind == ITEMBOOK_GOAL) return itembook_check_goal(book, parks);
    return parks->seq == 0 ? ITEMBOOK_APPLIED : ITEMBOOK_NO_SUCH_GOAL;
}

itembook_answer itembook_goal_opened(const itembook *book, const itembook_item *fact, const itembook_key *parks) {
    place where = place_below(book, &fact->parent);
    itembook_cause cause = itembook_cause_of(fact);
    uint32_t same = itembook_slot_of_cause(book, &cause);
    uint32_t slot = free_slot(book);
    itembook_answer answer = {.rc = check_fact(book, fact, &where)};
    if (answer.rc != ITEMBOOK_APPLIED) return answer;
    if (same != ITEMBOOK_NONE) return (itembook_answer){.rc = ITEMBOOK_CAUSE_IS_OPEN, .there = book->rows[same].item.key};
    answer.rc = check_room(book, &where, slot);
    if (answer.rc == ITEMBOOK_APPLIED) answer.rc = check_kind(book, fact, parks);
    if (answer.rc == ITEMBOOK_APPLIED) {
        enter(book, fact, &where, slot);
        if (fact->kind == ITEMBOOK_GOAL) itembook_count_goal(book, parks);
    }
    return answer;
}

itembook_answer itembook_opened(const itembook *book, const itembook_item *fact) {
    return itembook_goal_opened(book, fact, &(itembook_key){0});
}
