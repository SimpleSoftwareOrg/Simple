#ifndef LIB_DRV_TREEPUT_SRC_TREEPUT_PARTS_H
#define LIB_DRV_TREEPUT_SRC_TREEPUT_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/treeput/treeput.h"

__attribute__((warn_unused_result)) treeput_rc treeput_code(int64_t answer);
__attribute__((warn_unused_result)) treeput_place treeput_outer(const treeput *folder, const char *name);
__attribute__((warn_unused_result)) treeput_rc treeput_replace(treeput *folder, const treeput_place *place, const treerows_row *row, core_str_t bytes);

__attribute__((warn_unused_result)) core_str_t treeput_folder_of(core_str_t path);
__attribute__((warn_unused_result)) treeput_rc treeput_enter(treeput *folder);
void treeput_leave(treeput *folder);
__attribute__((warn_unused_result)) treeput_rc treeput_find_place(treeput *folder, core_str_t path, bool make, treeput_place *place);

__attribute__((warn_unused_result)) treeput_rc treeput_clear(treeput *folder);
__attribute__((warn_unused_result)) treeput_rc treeput_put_away(treeput *folder, const treeput_place *place);

__attribute__((warn_unused_result)) treeput_rc treeput_step(treeput *folder, const treerows_view *held, const treerows_view *wanted);

#endif
