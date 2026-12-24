#ifndef LIB_DS_ITEMBOOK_TESTS_ITEMBOOK_KIT_H
#define LIB_DS_ITEMBOOK_TESTS_ITEMBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itembook/itembook.h"

enum { KIT_ROWS = 4200, KIT_FEW = 200, KIT_TIME = 1000, KIT_STAGE = 5 };

const itembook *itembook_kit_begin(uint32_t capacity);
itembook_key itembook_kit_key(uint64_t seq);
itembook_item itembook_kit_item(uint64_t seq, uint64_t parent);
itembook_answer itembook_kit_enter(const itembook_item *item);
itembook_rc itembook_kit_open(uint64_t seq, uint64_t parent);
itembook_rc itembook_kit_move(uint64_t seq, uint32_t table, uint32_t stage);
itembook_rc itembook_kit_wait(uint64_t seq, uint64_t other);
itembook_rc itembook_kit_free(uint64_t seq, uint64_t other);
itembook_rc itembook_kit_close(uint64_t seq);
itembook_rc itembook_kit_close_at(uint64_t seq, uint64_t time_ms);
itembook_rc itembook_kit_double(uint64_t seq, uint64_t other);
const itembook_row *itembook_kit_row(uint64_t seq);
bool itembook_kit_waits(uint64_t seq);
itembook_why itembook_kit_why(uint64_t seq, uint64_t other);
uint32_t itembook_kit_state_pairs(void);
uint32_t itembook_kit_state_open(void);
uint32_t itembook_kit_state_ended(void);
void itembook_kit_remember(void);
bool itembook_kit_unchanged(void);
bool itembook_kit_tree_is_zero(void);

#endif
