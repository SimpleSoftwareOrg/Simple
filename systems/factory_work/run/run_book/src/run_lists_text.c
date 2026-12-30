#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_book/run_book_lists.h"

const run_issues_book *run_lists_of(const run_lists_table *table, uint32_t project) {
    if (table == NULL || project == 0u) return NULL;
    for (uint32_t index = 0; index < RUN_LISTS_SLOTS; index++) {
        if (table->slots[index].project == project) return &table->slots[index].book;
    }
    return NULL;
}
