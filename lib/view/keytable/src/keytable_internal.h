#ifndef LIB_VIEW_KEYTABLE_SRC_KEYTABLE_INTERNAL_H
#define LIB_VIEW_KEYTABLE_SRC_KEYTABLE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/keytable/keytable.h"

__attribute__((warn_unused_result)) bool keytable_same(keytable_key left, keytable_key right);
__attribute__((warn_unused_result)) bool keytable_is_kept(keytable_key key);
__attribute__((warn_unused_result)) bool keytable_is_typed(keytable_key key);
__attribute__((warn_unused_result)) core_str_t keytable_place_of(const keytable *table, uint32_t action);

#endif
