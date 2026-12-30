#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itemup/itemup.h"
#include "lib/ds/itemup/src/itemup_internal.h"

static bool has_proof(const itemup_proof *proof) {
    static const uint8_t no_paper[ITEMUP_HASH_BYTES];
    if (proof->kind == ITEMUP_FAILING_EXAMPLE) return proof->example != 0;
    return proof->kind == ITEMUP_MEASUREMENT && memcmp(proof->paper, no_paper, sizeof no_paper) != 0;
}

static itemup_word check(const itembook_row *item, const itemup_trouble *trouble) {
    if (item == NULL) return ITEMUP_NO_SUCH_ITEM;
    if (item->how != ITEMBOOK_OPEN) return ITEMUP_ITEM_CLOSED;
    if (trouble->problem < ITEMUP_NOT_POSSIBLE || trouble->problem > ITEMUP_FOLDER_NOT_GIVEN) return ITEMUP_UNKNOWN_PROBLEM;
    return has_proof(&trouble->proof) ? ITEMUP_GOES_UP : ITEMUP_ORDINARY_FAULT;
}

bool itemup_begin(itemup_view *view, const itemup_trouble *trouble) {
    itemup_answer *answer = view->answer;
    memset(answer, 0, sizeof *answer);
    view->item = trouble->item.seq == 0 ? NULL : itembook_find(view->book, &trouble->item);
    view->level = view->item;
    answer->word = check(view->item, trouble);
    answer->trouble = *trouble;
    return answer->word == ITEMUP_GOES_UP;
}

void itemup_add(itemup_answer *answer, const itembook_row *row, itemup_act act, bool waits) {
    itemup_change *change = &answer->changes[answer->count];
    change->item = row->item.key;
    change->act = act;
    change->waits_for_person = waits;
    answer->count++;
}

static void pause_branch(const itemup_view *view) {
    const itembook_row *top = view->level;
    for (const itembook_row *row = top; row != NULL; row = itemup_next(view->book, row, top)) {
        if (row->how == ITEMBOOK_OPEN && itemup_stops(view, row, top)) itemup_add(view->answer, row, ITEMUP_PAUSES, false);
    }
}

void itemup_go_up(const itemup_view *view) {
    const itembook_row *above = itemup_above(view->book, view->level);
    itemup_answer *answer = view->answer;
    bool asks = above == NULL || answer->trouble.ups >= ITEMUP_TIMES_MOST;
    answer->word = asks ? ITEMUP_ASKS : ITEMUP_GOES_UP;
    answer->trouble.level = asks ? view->level->item.key : above->item.key;
    if (!asks) {
        answer->trouble.ups++;
        itemup_add(answer, above, ITEMUP_DESIGNS_AGAIN, false);
    }
    pause_branch(view);
}

void itemup_raised(const itembook *book, const itemup_trouble *trouble, itemup_answer *answer) {
    itemup_view view = {.book = book, .answer = answer};
    if (itemup_begin(&view, trouble)) itemup_go_up(&view);
}
