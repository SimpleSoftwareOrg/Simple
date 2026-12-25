#ifndef LIB_DS_ITEMUP_TESTS_ITEMUP_KIT_H
#define LIB_DS_ITEMUP_TESTS_ITEMUP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itemup/itemup.h"

enum { ITEMUP_KIT_PERSON = 7, ITEMUP_KIT_NAME = 100, ITEMUP_KIT_PARTS = 16 };

void itemup_kit_twelve(void);
void itemup_kit_begin(void);
void itemup_kit_open(uint32_t seq, uint32_t parent);
void itemup_kit_open_for(uint32_t seq, uint32_t parent, uint32_t part);
void itemup_kit_close(uint32_t seq, itembook_how how);
void itemup_kit_other_event(uint32_t seq);
void itemup_kit_new_link(uint32_t seq, uint32_t other);
void itemup_kit_leaves(uint32_t seq);
uint32_t itemup_kit_agree(itemup_agreed_kind kind, uint32_t person, bool changes);
void itemup_kit_rests(uint32_t agreed, uint32_t seq);
itemup_redesign *itemup_kit_given(void);
const itembook *itemup_kit_book(void);
itemup_trouble itemup_kit_trouble(uint32_t seq);
const itemup_answer *itemup_kit_raise(const itemup_trouble *trouble);
const itemup_answer *itemup_kit_redesign(const itemup_trouble *trouble);
bool itemup_kit_acts(const char *wanted);
bool itemup_kit_waits(const char *wanted);
bool itemup_kit_is(const itembook_key *key, uint32_t seq);

#endif
