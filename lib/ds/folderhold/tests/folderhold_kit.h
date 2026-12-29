#ifndef LIB_DS_FOLDERHOLD_TESTS_FOLDERHOLD_KIT_H
#define LIB_DS_FOLDERHOLD_TESTS_FOLDERHOLD_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/folderhold/folderhold.h"

folderhold *folderhold_kit_begin(void);
folderhold *folderhold_kit_filled(void);
folderhold_answer folderhold_kit_take(uint64_t owner, folderhold_kind kind, const char *path);
folderhold_answer folderhold_kit_list(uint64_t owner, folderhold_kind kind, const char *const *paths, uint32_t count);
folderhold_answer folderhold_kit_many(uint64_t owner, folderhold_kind kind, const char *stem, uint32_t count);
uint32_t folderhold_kit_free(folderhold *book, uint64_t owner);
uint32_t folderhold_kit_free_kind(folderhold *book, uint64_t owner, folderhold_kind kind);
uint32_t folderhold_kit_meets(uint64_t owner, const char *path);
bool folderhold_kit_row_is(uint32_t place, uint64_t owner, uint32_t kinds, const char *path);
void folderhold_kit_remember(void);
bool folderhold_kit_unchanged(void);
bool folderhold_kit_zero_from(uint32_t place);

#endif
