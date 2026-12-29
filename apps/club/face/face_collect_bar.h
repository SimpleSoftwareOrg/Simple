#ifndef APPS_CLUB_FACE_FACE_COLLECT_BAR_H
#define APPS_CLUB_FACE_FACE_COLLECT_BAR_H

#include <stdbool.h>

#include "apps/club/face/face_collect_day.h"

__attribute__((warn_unused_result)) bool face_collect_bar(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer);
__attribute__((warn_unused_result)) core_str_t face_bar_title(const face_day_from *from, const face_day_ask *ask, bool is_group);

#endif
