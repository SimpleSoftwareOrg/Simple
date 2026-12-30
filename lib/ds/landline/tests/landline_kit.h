#ifndef LIB_DS_LANDLINE_TESTS_LANDLINE_KIT_H
#define LIB_DS_LANDLINE_TESTS_LANDLINE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landline/landline.h"

enum { KIT_CHANGE = 1000, KIT_CHECK = 500, KIT_NOT_CURRENT = 9999 };

__attribute__((warn_unused_result)) bool landline_kit_begin(landline *line, uint32_t count);
__attribute__((warn_unused_result)) landline_rc landline_kit_join(landline *line, uint32_t seat);
__attribute__((warn_unused_result)) landline_rc kit_join_version(landline *line, uint32_t seat, uint32_t change);
__attribute__((warn_unused_result)) landline_rc kit_join_repair(landline *line, uint32_t seat);
__attribute__((warn_unused_result)) landline_rc kit_leave(landline *line, uint32_t seat);
__attribute__((warn_unused_result)) landline_rc kit_landing(landline *line, uint64_t digest);
__attribute__((warn_unused_result)) landline_rc kit_landed(landline *line, uint64_t digest);
__attribute__((warn_unused_result)) landline_rc kit_main_moved(landline *line, uint32_t number);
__attribute__((warn_unused_result)) landline_rc kit_main_red(landline *line, uint32_t check);
__attribute__((warn_unused_result)) landline_rc kit_main_green(landline *line, uint32_t check);
__attribute__((warn_unused_result)) landline_rc landline_kit_start(landline *line, uint32_t build, uint32_t depth);
__attribute__((warn_unused_result)) landline_rc landline_kit_end(landline *line, uint32_t build, landline_how how, uint32_t reds);
__attribute__((warn_unused_result)) landline_rc kit_clear(landline *line, uint32_t build, uint32_t check);
__attribute__((warn_unused_result)) landline_rc kit_hold(landline *line, uint32_t seat, uint32_t blocker);
__attribute__((warn_unused_result)) const landline_build *landline_kit_build(const landline *line, uint32_t build);
__attribute__((warn_unused_result)) uint32_t kit_depth(const landline *line, uint32_t build);

#endif
