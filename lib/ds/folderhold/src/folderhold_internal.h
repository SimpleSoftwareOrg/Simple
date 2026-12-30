#ifndef LIB_DS_FOLDERHOLD_SRC_FOLDERHOLD_INTERNAL_H
#define LIB_DS_FOLDERHOLD_SRC_FOLDERHOLD_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/folderhold/folderhold.h"

__attribute__((warn_unused_result)) bool folderhold_sound(core_str_t path);
__attribute__((warn_unused_result)) bool folderhold_meet(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool folderhold_known(folderhold_kind kind);
__attribute__((warn_unused_result)) core_str_t folderhold_path_of(const folderhold_row *row);
__attribute__((warn_unused_result)) uint32_t folderhold_index_of(const folderhold *book, uint64_t owner, core_str_t path);

#endif
