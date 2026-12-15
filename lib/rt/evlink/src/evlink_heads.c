#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/src/evlink_internal.h"

static bool same_head(const evlink_head *row, const ev_catalog *catalog, uint16_t length) {
    return row->catalog == catalog && row->entries == catalog->entries && row->length == length;
}

static evlink_head *head_row(const evlink *links, const ev_catalog *catalog, uint16_t length) {
    for (uint32_t index = 0; index < links->args.head_cap; index++) {
        evlink_head *row = &links->args.head_rows[index];
        if (row->catalog == NULL || same_head(row, catalog, length)) return row;
    }
    return NULL;
}

bool evlink_catalog_head(const evlink *links, const ev_catalog *catalog, uint16_t length, uint8_t *head) {
    evlink_head *row = catalog == NULL || links->args.head_rows == NULL ? NULL : head_row(links, catalog, length);
    if (row != NULL && row->catalog != NULL) {
        memcpy(head, row->head, EVLINK_HEAD_BYTES);
        return true;
    }
    if (!evcat_head(catalog, length, head)) return false;
    if (row == NULL) return true;
    *row = (evlink_head){.catalog = catalog, .entries = catalog->entries, .length = length};
    memcpy(row->head, head, EVLINK_HEAD_BYTES);
    return true;
}
