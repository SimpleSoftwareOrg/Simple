#ifndef LIB_DS_ITEMBOOK_SRC_ITEMBOOK_INTERNAL_H
#define LIB_DS_ITEMBOOK_SRC_ITEMBOOK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itembook/itembook.h"

enum { ITEMBOOK_NONE = SLOTINDEX_NONE };

__attribute__((warn_unused_result)) uint32_t itembook_slot_of(const itembook *book, const itembook_key *key);
__attribute__((warn_unused_result)) uint32_t itembook_slot_of_cause(const itembook *book, const itembook_cause *cause);
__attribute__((warn_unused_result)) itembook_cause itembook_cause_of(const itembook_item *item);
void itembook_list_key(const itembook *book, uint32_t slot);
void itembook_unlist_key(const itembook *book, uint32_t slot);
void itembook_list_cause(const itembook *book, uint32_t slot);
void itembook_end_cause(const itembook *book, uint32_t slot, const itembook_version *version);
void itembook_hand_over(const itembook *book, uint32_t slot, const itembook_key *matter);
void itembook_drop_pairs(itembook_state *state, uint32_t slot);
void itembook_end_title(itembook_item *item);
__attribute__((warn_unused_result)) bool itembook_same_key(const itembook_key *left, const itembook_key *right);
__attribute__((warn_unused_result)) itembook_rc itembook_check_open(const itembook *book, uint32_t slot);
void itembook_no_limit(itembook_row *row);
void itembook_end_work(const itembook *book, uint32_t slot);
__attribute__((warn_unused_result)) itembook_rc itembook_check_goal(const itembook *book, const itembook_key *parks);
void itembook_count_goal(const itembook *book, const itembook_key *parks);

#endif
