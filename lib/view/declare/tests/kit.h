#ifndef LIB_VIEW_DECLARE_TESTS_KIT_H
#define LIB_VIEW_DECLARE_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/declare/declare.h"

enum { KIT_GUARD_BYTES = 16, KIT_SLOTS = 5, KIT_SLOT_BYTES = 16400 };

__attribute__((warn_unused_result)) const char *view_declare_kit_filled(uint8_t slot, char fill, size_t count);
__attribute__((warn_unused_result)) uint32_t kit_write_guarded(const declare_table *table, declare_ref ref, uint32_t capacity, bool *intact);
__attribute__((warn_unused_result)) const unsigned char *view_declare_kit_wire(void);
__attribute__((warn_unused_result)) bool kit_view_matches(const declare_table *table, declare_ref ref, const declare_view *view);
__attribute__((warn_unused_result)) bool kit_round_trip(const declare_table *table, declare_ref ref);
__attribute__((warn_unused_result)) declare_ref kit_ref(uint8_t row_kind, uint16_t row);

#endif
