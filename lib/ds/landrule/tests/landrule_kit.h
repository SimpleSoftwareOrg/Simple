#ifndef LIB_DS_LANDRULE_TESTS_LANDRULE_KIT_H
#define LIB_DS_LANDRULE_TESTS_LANDRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landline/landline.h"

enum { KIT_CHECK = 500, KIT_REQUIRED = 40 };

__attribute__((warn_unused_result)) bool rulekit_begin(landline *line, uint32_t count);
__attribute__((warn_unused_result)) bool rulekit_begin_full(landline *line, uint32_t time_s);
__attribute__((warn_unused_result)) bool rulekit_begin_repairs(landline *line, uint32_t time_s);
__attribute__((warn_unused_result)) landline_rc rulekit_join(landline *line, uint32_t seat);
__attribute__((warn_unused_result)) landline_rc rulekit_join_repair(landline *line, uint32_t seat);
__attribute__((warn_unused_result)) landline_rc rulekit_join_as(landline *line, uint32_t seat, uint16_t repair, bool alone);
__attribute__((warn_unused_result)) landline_rc rulekit_leave(landline *line, uint32_t seat);
__attribute__((warn_unused_result)) landline_rc rulekit_hold(landline *line, uint32_t seat, uint32_t blocker);
__attribute__((warn_unused_result)) landline_rc rulekit_open(landline *line, uint32_t depth);
__attribute__((warn_unused_result)) landline_rc rulekit_land(landline *line, uint32_t depth);
__attribute__((warn_unused_result)) landline_rc rulekit_main_moved(landline *line, uint32_t number);
__attribute__((warn_unused_result)) landline_rc rulekit_main_red(landline *line, uint32_t check, uint32_t time_s);
__attribute__((warn_unused_result)) landline_rc rulekit_main_green(landline *line, uint32_t check);
__attribute__((warn_unused_result)) landline_rc rulekit_start(landline *line, uint32_t build, uint32_t depth, uint32_t time_s);
__attribute__((warn_unused_result)) landline_rc rulekit_end(landline *line, uint32_t build, landline_how how, uint32_t reds);
__attribute__((warn_unused_result)) landline_rc rulekit_end_seen(landline *line, uint32_t build, uint32_t required, uint32_t seen);
__attribute__((warn_unused_result)) landline_rc rulekit_green(landline *line, uint32_t build, uint32_t depth, uint32_t time_s);
__attribute__((warn_unused_result)) landline_rc rulekit_clear(landline *line, uint32_t build, uint32_t check);

#endif
