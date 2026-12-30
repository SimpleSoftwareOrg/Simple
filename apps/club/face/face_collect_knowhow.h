#ifndef APPS_CLUB_FACE_FACE_COLLECT_KNOWHOW_H
#define APPS_CLUB_FACE_FACE_COLLECT_KNOWHOW_H

#include <stdbool.h>

#include "apps/club/face/face_collect_day.h"

__attribute__((warn_unused_result)) bool face_is_knowhow(const face_look *look);
__attribute__((warn_unused_result)) bool face_collect_knowhow(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer);
__attribute__((warn_unused_result)) core_str_t face_knowhow_title(const face_day_from *from, const face_day_ask *ask);

#endif
