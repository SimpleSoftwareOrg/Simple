#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_part.h"

static bool is_list(uint16_t operation) {
    return operation == ICASH_OP_ITEMS || operation == ICASH_OP_GROUPS;
}

void outside_status_list_page(outside_status_list *list, const icash_started *started) {
    icash_arg arg;
    if (!is_list(started->operation)) return;
    memcpy(&arg, started->arg, sizeof arg);
    list->seen = arg.offset;
    if (arg.offset == 0) list->put = 0;
}

static uint32_t pages_of(uint16_t operation) {
    return operation == ICASH_OP_GROUPS ? (uint32_t)ICASH_LIST_GROUP_PAGES : (uint32_t)ICASH_LIST_ITEM_PAGES;
}

void outside_status_list_read(outside_status_list *list, const icash_ended *ended) {
    bool groups = ended->operation == ICASH_OP_GROUPS;
    uint8_t *cut = &list->cut[groups ? OUTSIDE_STATUS_LIST_GROUPS : OUTSIDE_STATUS_LIST_ITEMS];
    icash_done done;
    if (!is_list(ended->operation)) return;
    memcpy(&done, ended->done, sizeof done);
    if ((done.flags & ICASH_DONE_END) != 0) {
        *cut = icash_list_whole(&done, list->seen, list->put) ? 0u : 1u;
        return;
    }
    list->put = done.put > UINT32_MAX - list->put ? UINT32_MAX : list->put + done.put;
    if ((uint64_t)list->seen + done.rows >= (uint64_t)pages_of(ended->operation) * ICASH_LIST_PAGE_ROWS) *cut = 1;
}
