#ifndef LIB_MOD_RELBOOK_SRC_RELBOOK_INNER_H
#define LIB_MOD_RELBOOK_SRC_RELBOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/relbook/relbook.h"

typedef struct relbook_desk {
    relbook_book after;
    relplan plan;
    reldecl declaration;
} relbook_desk;

typedef struct relbook_order {
    const release_ordered *event;
    ev_bytes tail;
} relbook_order;

__attribute__((warn_unused_result)) bool relbook_check(relbook_desk *desk, const relbook_table *table, const relbook_order *order, release_ended *refused);
__attribute__((warn_unused_result)) uint32_t relbook_property(const relbook_table *table, core_str_t name);
__attribute__((warn_unused_result)) release_moved relbook_move(const relbook_row *row, const relbook_table *table);

#endif
