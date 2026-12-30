#ifndef LIB_VIEW_PAGEBLOCKS_MOMENT_PAGEBLOCKS_MOMENT_H
#define LIB_VIEW_PAGEBLOCKS_MOMENT_PAGEBLOCKS_MOMENT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/may/may.h"

__attribute__((warn_unused_result)) bool pageblocks_same_person(const may_person *before, int64_t before_s, const may_person *now, int64_t now_s);

#endif
