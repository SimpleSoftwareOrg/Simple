#ifndef LIB_DS_GROWTHRULE_TESTS_GROWTHRULE_KIT_H
#define LIB_DS_GROWTHRULE_TESTS_GROWTHRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/growthrule/growthrule.h"

enum { GROWTHRULE_KIT_ROWS = 61, GROWTHRULE_KIT_HOURS = 400, GROWTHRULE_KIT_MOST_HOURS = 5000 };

__attribute__((warn_unused_result)) growthrule_hour *growthrule_kit_hour(uint32_t first_jobs, uint64_t first_wait_ms, uint32_t more_jobs,
                                                                         uint64_t more_wait_ms);
__attribute__((warn_unused_result)) growthrule_waits *growthrule_kit_rows(void);
__attribute__((warn_unused_result)) growthrule_hours *growthrule_kit_days(const uint32_t *days, uint32_t count);
__attribute__((warn_unused_result)) uint32_t *growthrule_kit_figures(void);
__attribute__((warn_unused_result)) growthrule_now growthrule_kit_plain_now(const growthrule_rule *rule, const growthrule_hour *hour,
                                                                            growthrule_verdict before);
__attribute__((warn_unused_result)) growthrule_ahead growthrule_kit_plain_ahead(const growthrule_hours *hours);
__attribute__((warn_unused_result)) bool growthrule_kit_same_now(const growthrule_now *mine, const growthrule_now *plain);
__attribute__((warn_unused_result)) bool growthrule_kit_same_ahead(const growthrule_ahead *mine, const growthrule_ahead *plain);

#endif
