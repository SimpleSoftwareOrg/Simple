#ifndef LIB_DS_WHOLEASK_SRC_WHOLEASK_INTERNAL_H
#define LIB_DS_WHOLEASK_SRC_WHOLEASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/wholeask/wholeask.h"

enum { WHOLEASK_ALL_MODES = BUILDASK_RELEASE | BUILDASK_SANITIZER | BUILDASK_FUZZ };

__attribute__((warn_unused_result)) core_str_t wholeask_next(core_str_t *list);
__attribute__((warn_unused_result)) uint64_t wholeask_count(core_str_t list);
__attribute__((warn_unused_result)) uint32_t wholeask_mode_count(uint32_t modes);
__attribute__((warn_unused_result)) bool wholeask_is_whole(const buildask_question *question);
void wholeask_sort(uint64_t *values, uint32_t count);
void wholeask_fill(const wholeask_case *given, wholeask_room *room);
__attribute__((warn_unused_result)) uint64_t wholeask_deal(const wholeask_case *given, uint32_t parts, wholeask_room *room);
__attribute__((warn_unused_result)) bool wholeask_counts(buildask_judged judged);
void wholeask_sum(const wholeask_answers *answers, const buildask_judged *judged, uint32_t parts, buildask_answer *into);

#endif
