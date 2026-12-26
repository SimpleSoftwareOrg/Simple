#ifndef LIB_DS_LANDRULE_TESTS_LANDRULE_KIT_H
#define LIB_DS_LANDRULE_TESTS_LANDRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landline/landline.h"

enum { KIT_CHECK = 500, KIT_REQUIRED = 40 };

void rulekit_begin(landline *line, uint32_t count);
void rulekit_begin_full(landline *line, uint32_t time_s);
void rulekit_begin_repairs(landline *line, uint32_t time_s);
landline_rc rulekit_join(landline *line, uint32_t seat);
landline_rc rulekit_join_repair(landline *line, uint32_t seat);
landline_rc rulekit_join_as(landline *line, uint32_t seat, uint16_t repair, bool alone);
landline_rc rulekit_leave(landline *line, uint32_t seat);
landline_rc rulekit_hold(landline *line, uint32_t seat, uint32_t blocker);
landline_rc rulekit_open(landline *line, uint32_t depth);
landline_rc rulekit_land(landline *line, uint32_t depth);
landline_rc rulekit_main_moved(landline *line, uint32_t number);
landline_rc rulekit_main_red(landline *line, uint32_t check, uint32_t time_s);
landline_rc rulekit_main_green(landline *line, uint32_t check);
landline_rc rulekit_start(landline *line, uint32_t build, uint32_t depth, uint32_t time_s);
landline_rc rulekit_end(landline *line, uint32_t build, landline_how how, uint32_t reds);
landline_rc rulekit_end_seen(landline *line, uint32_t build, uint32_t required, uint32_t seen);
landline_rc rulekit_green(landline *line, uint32_t build, uint32_t depth, uint32_t time_s);
landline_rc rulekit_clear(landline *line, uint32_t build, uint32_t check);

#endif
