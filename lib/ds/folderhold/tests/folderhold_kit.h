#ifndef LIB_DS_FOLDERHOLD_TESTS_FOLDERHOLD_KIT_H
#define LIB_DS_FOLDERHOLD_TESTS_FOLDERHOLD_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/folderhold/folderhold.h"

__attribute__((warn_unused_result)) folderhold *folderhold_kit_begin(void);
__attribute__((warn_unused_result)) folderhold *folderhold_kit_filled(void);
__attribute__((warn_unused_result)) folderhold_answer folderhold_kit_take(uint64_t owner, folderhold_kind kind, const char *path);
__attribute__((warn_unused_result)) folderhold_answer folderhold_kit_list(uint64_t owner, folderhold_kind kind, const char *const *paths, uint32_t count);
__attribute__((warn_unused_result)) folderhold_answer folderhold_kit_many(uint64_t owner, folderhold_kind kind, const char *stem, uint32_t count);
__attribute__((warn_unused_result)) uint32_t folderhold_kit_free(folderhold *book, uint64_t owner);
__attribute__((warn_unused_result)) uint32_t folderhold_kit_free_kind(folderhold *book, uint64_t owner, folderhold_kind kind);
__attribute__((warn_unused_result)) uint32_t folderhold_kit_meets(uint64_t owner, const char *path);
__attribute__((warn_unused_result)) bool folderhold_kit_row_is(uint32_t place, uint64_t owner, uint32_t kinds, const char *path);
void folderhold_kit_remember(void);
__attribute__((warn_unused_result)) bool folderhold_kit_unchanged(void);
__attribute__((warn_unused_result)) bool folderhold_kit_zero_from(uint32_t place);

#endif
