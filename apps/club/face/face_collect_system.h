#ifndef APPS_CLUB_FACE_FACE_COLLECT_SYSTEM_H
#define APPS_CLUB_FACE_FACE_COLLECT_SYSTEM_H

#include <stdbool.h>

#include "apps/club/face/face_collect_day.h"

__attribute__((warn_unused_result)) bool face_is_system(const face_look *look);
__attribute__((warn_unused_result)) bool face_shows_system(const face_day_ask *ask);
__attribute__((warn_unused_result)) bool face_collect_system(const face_day_ask *ask, face_day_answer *answer);

#endif
