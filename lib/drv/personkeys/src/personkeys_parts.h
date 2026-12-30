#ifndef LIB_DRV_PERSONKEYS_SRC_PERSONKEYS_PARTS_H
#define LIB_DRV_PERSONKEYS_SRC_PERSONKEYS_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/personkeys/personkeys.h"

__attribute__((warn_unused_result)) uint32_t personkeys_number(const uint8_t *bytes, size_t width);
void personkeys_number_put(uint8_t *bytes, size_t width, uint32_t number);

__attribute__((warn_unused_result)) size_t personkeys_place(const personkeys *store, personkeys_owner owner);
__attribute__((warn_unused_result)) bool personkeys_at(const personkeys *store, size_t place, personkeys_owner owner);
__attribute__((warn_unused_result)) const personkeys_row *personkeys_find(const personkeys *store, personkeys_owner owner);
__attribute__((warn_unused_result)) bool personkeys_full(const personkeys *store, uint8_t sort);
__attribute__((warn_unused_result)) personkeys_row *personkeys_insert(personkeys *store, size_t place, personkeys_owner owner);
void personkeys_drop(personkeys *store, size_t place);
__attribute__((warn_unused_result)) personkeys_rc personkeys_bury(personkeys *store, personkeys_owner owner, uint32_t day);

__attribute__((warn_unused_result)) uint32_t personkeys_day(uint64_t now_seconds);
__attribute__((warn_unused_result)) bool personkeys_waits(const personkeys_row *row);
__attribute__((warn_unused_result)) bool personkeys_passed(const personkeys *store, personkeys_owner owner);
void personkeys_forget_due(personkeys *store, uint64_t now_seconds);
void personkeys_forget_unlisted(personkeys *store, size_t listed);
__attribute__((warn_unused_result)) uint32_t personkeys_erased(const personkeys *store);

__attribute__((warn_unused_result)) bool personkeys_draw(const personkeys *store, uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) bool personkeys_owner_ok(personkeys_owner owner);
__attribute__((warn_unused_result)) personkeys_owner personkeys_owner_of(const uint8_t bytes[PERSONKEYS_ID_BYTES]);

__attribute__((warn_unused_result)) personkeys_rc personkeys_book_load(personkeys *store);
__attribute__((warn_unused_result)) personkeys_rc personkeys_list_load(personkeys *store, size_t *count);
__attribute__((warn_unused_result)) bool personkeys_book_save(personkeys *store);
__attribute__((warn_unused_result)) personkeys_rc personkeys_settle(personkeys *store);
__attribute__((warn_unused_result)) size_t personkeys_list_fill(personkeys *store);

__attribute__((warn_unused_result)) bool personkeys_book_sound(const personkeys *store, bool old_form);
__attribute__((warn_unused_result)) bool personkeys_list_sound(const personkeys *store, size_t count, bool old_form);

#endif
