#ifndef LIB_DS_ITEMBOOK_TESTS_ITEMBOOK_KIT_H
#define LIB_DS_ITEMBOOK_TESTS_ITEMBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itembook/itembook.h"

enum { KIT_ROWS = 4200, KIT_FEW = 200, KIT_TIME = 1000, KIT_STAGE = 5, KIT_WHY = 4 };

enum { KIT_BY_NEED = 1 << (KIT_WHY - 1), KIT_BY_DOUBLE = 1 << (ITEMBOOK_WHY_DOUBLE - 1) };

const itembook *itembook_kit_begin(uint32_t capacity);
itembook_key itembook_kit_key(uint64_t seq);
itembook_item itembook_kit_item(uint64_t seq, uint64_t parent);
itembook_answer itembook_kit_enter(const itembook_item *item);
itembook_answer itembook_kit_enter_cause(uint64_t seq, uint64_t parent, const itembook_cause *cause);
itembook_rc itembook_kit_open(uint64_t seq, uint64_t parent);
itembook_rc itembook_kit_move(uint64_t seq, uint32_t table);
itembook_rc itembook_kit_begin_stage(uint64_t seq, uint32_t stage);
itembook_rc itembook_kit_end_stage(uint64_t seq, uint32_t stage);
uint64_t itembook_kit_stages(uint64_t seq);
itembook_rc itembook_kit_name(uint64_t seq, char letter, uint32_t title_length);
itembook_rc itembook_kit_wait(uint64_t seq, uint64_t other);
itembook_rc itembook_kit_free(uint64_t seq, uint64_t other);
itembook_rc itembook_kit_wait_why(uint64_t seq, uint64_t other, uint32_t why);
itembook_rc itembook_kit_free_why(uint64_t seq, uint64_t other, uint32_t why);
itembook_rc itembook_kit_close(uint64_t seq);
itembook_rc itembook_kit_close_at(uint64_t seq, uint64_t time_ms);
itembook_rc itembook_kit_double(uint64_t seq, uint64_t other);
const itembook_row *itembook_kit_row(uint64_t seq);
bool itembook_kit_waits(uint64_t seq);
uint32_t itembook_kit_why(uint64_t seq, uint64_t other);
uint32_t itembook_kit_state_pairs(void);
uint32_t itembook_kit_state_open(void);
uint32_t itembook_kit_state_ended(void);
void itembook_kit_remember(void);
bool itembook_kit_unchanged(void);
bool itembook_kit_tree_is_zero(void);

#endif
