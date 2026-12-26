#include <string.h>

#include "lib/mod/switches/src/switches_glue.h"

void switches_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const switches_table *table = switches_read_table(view);
    switches_declared declared = {0};
    uint32_t rows;
    unsigned char *tail;
    (void)head;
    (void)event;
    if (table == NULL || !switches_table_good(table)) return;
    rows = table->count;
    declared.count = table->count;
    tail = switches_emit_declared(out, &declared, rows * SWITCHES_ROW_BYTES);
    if (tail == NULL) return;
    for (uint32_t index = 0; index < rows; index++) {
        switches_row row = switches_row_of(&table->codes[index]);
        memcpy(tail + (size_t)index * sizeof row, &row, sizeof row);
    }
    ev_commit(out);
}
