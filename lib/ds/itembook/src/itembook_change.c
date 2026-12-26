#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/itembook/itembook.h"
#include "lib/ds/itembook/src/itembook_internal.h"

itembook_rc itembook_check_open(const itembook *book, uint32_t slot) {
    if (slot == ITEMBOOK_NONE) return ITEMBOOK_NO_SUCH_ITEM;
    return book->rows[slot].how == ITEMBOOK_OPEN ? ITEMBOOK_APPLIED : ITEMBOOK_ITEM_CLOSED;
}

itembook_rc itembook_moved(const itembook *book, const itembook_move *fact) {
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_rc rc = itembook_check_open(book, slot);
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (book->rows[slot].item.table == fact->table) return ITEMBOOK_SAME_TABLE;
    book->rows[slot].item.table = fact->table;
    return ITEMBOOK_APPLIED;
}

static itembook_rc change_stage(const itembook *book, const itembook_stage *fact, bool opens) {
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_rc rc = itembook_check_open(book, slot);
    uint64_t stage;
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (fact->stage >= ITEMBOOK_STAGES_MOST) return ITEMBOOK_UNKNOWN_VALUE;
    stage = UINT64_C(1) << fact->stage;
    if (((book->rows[slot].item.stages & stage) != 0) == opens) return opens ? ITEMBOOK_SAME_STAGE : ITEMBOOK_STAGE_NOT_OPEN;
    book->rows[slot].item.stages ^= stage;
    return ITEMBOOK_APPLIED;
}

itembook_rc itembook_stage_opened(const itembook *book, const itembook_stage *fact) {
    return change_stage(book, fact, true);
}

itembook_rc itembook_stage_closed(const itembook *book, const itembook_stage *fact) {
    return change_stage(book, fact, false);
}

uint64_t itembook_stages(const itembook *book, const itembook_key *key) {
    uint32_t slot = itembook_slot_of(book, key);
    return slot == ITEMBOOK_NONE ? 0 : book->rows[slot].item.stages;
}

void itembook_end_title(itembook_item *item) {
    memset(item->title + item->title_length, 0, ITEMBOOK_TITLE_BYTES - item->title_length);
}

itembook_rc itembook_reworded(const itembook *book, const itembook_words *fact) {
    uint32_t slot = itembook_slot_of(book, &fact->item);
    itembook_rc rc = itembook_check_open(book, slot);
    itembook_item *item;
    if (rc != ITEMBOOK_APPLIED) return rc;
    if (fact->title_length > ITEMBOOK_TITLE_BYTES) return ITEMBOOK_TITLE_TOO_LONG;
    item = &book->rows[slot].item;
    item->words_length = fact->words_length;
    memcpy(item->words_hash, fact->words_hash, sizeof item->words_hash);
    if (fact->title_length == 0) return ITEMBOOK_APPLIED;
    item->title_length = fact->title_length;
    memcpy(item->title, fact->title, sizeof item->title);
    itembook_end_title(item);
    return ITEMBOOK_APPLIED;
}
