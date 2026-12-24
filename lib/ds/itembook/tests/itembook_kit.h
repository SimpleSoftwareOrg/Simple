#ifndef LIB_DS_ITEMBOOK_TESTS_ITEMBOOK_KIT_H
#define LIB_DS_ITEMBOOK_TESTS_ITEMBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itembook/itembook.h"

enum { KIT_ROWS = 4200, KIT_FEW = 200, KIT_TIME = 1000, KIT_STAGE = 5 };

const itembook *kit_begin(uint32_t capacity);
itembook_key kit_key(uint64_t seq);
itembook_item kit_item(uint64_t seq, uint64_t parent);
itembook_answer kit_enter(const itembook_item *item);
itembook_rc kit_open(uint64_t seq, uint64_t parent);
itembook_rc kit_move(uint64_t seq, uint32_t table, uint32_t stage);
itembook_rc kit_wait(uint64_t seq, uint64_t other);
itembook_rc kit_free(uint64_t seq, uint64_t other);
itembook_rc kit_close(uint64_t seq);
itembook_rc kit_close_at(uint64_t seq, uint64_t time_ms);
const itembook_row *kit_row(uint64_t seq);
bool kit_waits(uint64_t seq);
uint32_t kit_state_pairs(void);
uint32_t kit_state_open(void);
void kit_remember(void);
bool kit_unchanged(void);
bool kit_all_zero(void);

#endif
