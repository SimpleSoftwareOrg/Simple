#ifndef LIB_DRV_TREEPUT_SRC_TREEPUT_PARTS_H
#define LIB_DRV_TREEPUT_SRC_TREEPUT_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/treeput/treeput.h"

treeput_rc treeput_code(int64_t answer);
treeput_place treeput_outer(const treeput *folder, const char *name);
treeput_rc treeput_replace(treeput *folder, const treeput_place *place, const treerows_row *row, core_str_t bytes);

core_str_t treeput_folder_of(core_str_t path);
treeput_rc treeput_enter(treeput *folder);
void treeput_leave(treeput *folder);
treeput_rc treeput_find_place(treeput *folder, core_str_t path, bool make, treeput_place *place);

treeput_rc treeput_clear(treeput *folder);
treeput_rc treeput_put_away(treeput *folder, const treeput_place *place);

treeput_rc treeput_step(treeput *folder, const treerows_view *held, const treerows_view *wanted);

#endif
