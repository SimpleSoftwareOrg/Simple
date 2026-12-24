#ifndef LIB_DS_ITEMBOOK_SRC_ITEMBOOK_INTERNAL_H
#define LIB_DS_ITEMBOOK_SRC_ITEMBOOK_INTERNAL_H

#include <stdint.h>

#include "lib/ds/itembook/itembook.h"

enum { ITEMBOOK_NONE = SLOTINDEX_NONE };

uint32_t itembook_slot_of(const itembook *book, const itembook_key *key);
uint32_t itembook_slot_of_cause(const itembook *book, uint64_t cause);
void itembook_list(const itembook *book, uint32_t slot);
void itembook_unlist_key(const itembook *book, uint32_t slot);
void itembook_unlist_cause(const itembook *book, uint32_t slot);
void itembook_drop_pairs(itembook_state *state, uint32_t slot);

#endif
