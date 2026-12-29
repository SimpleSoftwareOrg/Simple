#ifndef APPS_CLUB_FACE_FACE_COLLECT_KEYS_H
#define APPS_CLUB_FACE_FACE_COLLECT_KEYS_H

#include "apps/club/face/face_collect_day.h"

__attribute__((warn_unused_result)) bool face_shows_keys(const face_day_ask *ask);
__attribute__((warn_unused_result)) bool face_is_keys(const face_look *look);
__attribute__((warn_unused_result)) bool face_collect_keys(const face_day_ask *ask, face_day_answer *answer);

#endif
