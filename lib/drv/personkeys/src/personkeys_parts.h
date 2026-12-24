#ifndef LIB_DRV_PERSONKEYS_SRC_PERSONKEYS_PARTS_H
#define LIB_DRV_PERSONKEYS_SRC_PERSONKEYS_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/personkeys/personkeys.h"

uint32_t personkeys_number(const uint8_t *bytes, size_t width);
void personkeys_number_put(uint8_t *bytes, size_t width, uint32_t number);

size_t personkeys_place(const personkeys *store, personkeys_owner owner);
bool personkeys_at(const personkeys *store, size_t place, personkeys_owner owner);
const personkeys_row *personkeys_find(const personkeys *store, personkeys_owner owner);
bool personkeys_full(const personkeys *store, uint8_t sort);
personkeys_row *personkeys_insert(personkeys *store, size_t place, personkeys_owner owner);
void personkeys_drop(personkeys *store, size_t place);
personkeys_rc personkeys_bury(personkeys *store, personkeys_owner owner);

bool personkeys_draw(const personkeys *store, uint8_t *bytes, size_t length);
bool personkeys_owner_ok(personkeys_owner owner);

personkeys_rc personkeys_book_load(personkeys *store);
personkeys_rc personkeys_list_load(personkeys *store, size_t *count);
bool personkeys_book_save(personkeys *store);
personkeys_rc personkeys_settle(personkeys *store);
size_t personkeys_list_fill(personkeys *store);

bool personkeys_book_sound(const personkeys *store);
bool personkeys_list_sound(const personkeys *store, size_t count);

#endif
