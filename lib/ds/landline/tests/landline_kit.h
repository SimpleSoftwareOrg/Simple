#ifndef LIB_DS_LANDLINE_TESTS_LANDLINE_KIT_H
#define LIB_DS_LANDLINE_TESTS_LANDLINE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landline/landline.h"

enum { KIT_CHANGE = 1000, KIT_CHECK = 500, KIT_NOT_CURRENT = 9999 };

bool kit_begin(landline *line, uint32_t count);
landline_rc kit_join(landline *line, uint32_t seat);
landline_rc kit_join_version(landline *line, uint32_t seat, uint32_t change);
landline_rc kit_join_repair(landline *line, uint32_t seat);
landline_rc kit_leave(landline *line, uint32_t seat);
landline_rc kit_landing(landline *line, uint64_t digest);
landline_rc kit_landed(landline *line, uint64_t digest);
landline_rc kit_main_moved(landline *line, uint32_t number);
landline_rc kit_main_red(landline *line, uint32_t check);
landline_rc kit_main_green(landline *line, uint32_t check);
landline_rc kit_start(landline *line, uint32_t build, uint32_t depth);
landline_rc kit_end(landline *line, uint32_t build, landline_how how, uint32_t reds);
landline_rc kit_clear(landline *line, uint32_t build, uint32_t check);
landline_rc kit_hold(landline *line, uint32_t seat, uint32_t blocker);
const landline_build *kit_build(const landline *line, uint32_t build);
uint32_t kit_depth(const landline *line, uint32_t build);

#endif
