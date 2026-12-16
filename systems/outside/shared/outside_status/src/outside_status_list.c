#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_part.h"

typedef struct list_row {
    uint16_t operation;
    uint8_t list;
    uint8_t pages;
} list_row;

static const list_row lists[] = {
    {ICASH_OP_ITEMS, OUTSIDE_STATUS_LIST_ITEMS, ICASH_LIST_ITEM_PAGES},
    {ICASH_OP_GROUPS, OUTSIDE_STATUS_LIST_GROUPS, ICASH_LIST_GROUP_PAGES},
    {ICASH_OP_COMPLETED, OUTSIDE_STATUS_LIST_COMPLETED, ICASH_LIST_PASS_PAGES},
    {ICASH_OP_DELETED, OUTSIDE_STATUS_LIST_DELETED, ICASH_LIST_SIDE_PAGES},
    {ICASH_OP_OPEN, OUTSIDE_STATUS_LIST_OPEN, ICASH_LIST_SIDE_PAGES},
};

static const list_row *row_of(uint16_t operation) {
    for (uint32_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        if (lists[index].operation == operation) return &lists[index];
    }
    return NULL;
}

void outside_status_list_page(outside_status_list *list, const icash_started *started) {
    const list_row *row = row_of(started->operation);
    icash_arg arg;
    if (row == NULL) return;
    memcpy(&arg, started->arg, sizeof arg);
    list->seen = arg.offset;
    if (arg.offset == 0) list->put = 0;
    if (row->list == OUTSIDE_STATUS_LIST_COMPLETED && arg.offset == 0 && (arg.flags & ICASH_ARG_GO_ON) == 0) list->pages = 0;
}

static bool whole(const outside_status_list *list, const list_row *row, const icash_done *done) {
    if (row->list != OUTSIDE_STATUS_LIST_ITEMS && row->list != OUTSIDE_STATUS_LIST_GROUPS) return true;
    return icash_list_whole(done, list->seen, list->put);
}

static bool at_limit(outside_status_list *list, const list_row *row, const icash_done *done) {
    uint32_t rows = (uint32_t)row->pages * ICASH_LIST_PAGE_ROWS;
    if (row->list != OUTSIDE_STATUS_LIST_COMPLETED) return (uint64_t)list->seen + done->rows >= rows;
    if (list->pages < UINT8_MAX) list->pages++;
    return list->pages >= row->pages;
}

void outside_status_list_read(outside_status_list *list, const icash_ended *ended) {
    const list_row *row = row_of(ended->operation);
    icash_done done;
    if (row == NULL) return;
    memcpy(&done, ended->done, sizeof done);
    if ((done.flags & ICASH_DONE_END) != 0) {
        list->cut[row->list] = whole(list, row, &done) ? 0u : 1u;
        return;
    }
    list->put = done.put > UINT32_MAX - list->put ? UINT32_MAX : list->put + done.put;
    if (at_limit(list, row, &done)) list->cut[row->list] = 1;
}
