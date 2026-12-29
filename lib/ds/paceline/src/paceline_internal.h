#ifndef LIB_DS_PACELINE_SRC_PACELINE_INTERNAL_H
#define LIB_DS_PACELINE_SRC_PACELINE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/paceline/paceline.h"

__attribute__((warn_unused_result)) uint64_t paceline_passed(int64_t from_us, int64_t until_us);
__attribute__((warn_unused_result)) uint64_t paceline_goal(const paceline_rule *rule);
__attribute__((warn_unused_result)) bool paceline_has_period(const paceline_reading *reading, int64_t now_us);
__attribute__((warn_unused_result)) bool paceline_is_fresh(const paceline_rule *rule, const paceline_reading *reading, int64_t now_us);

#endif
