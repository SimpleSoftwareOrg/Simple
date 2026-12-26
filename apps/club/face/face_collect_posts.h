#ifndef APPS_CLUB_FACE_FACE_COLLECT_POSTS_H
#define APPS_CLUB_FACE_FACE_COLLECT_POSTS_H

#include <stdbool.h>

#include "apps/club/face/face_collect_day.h"

bool face_is_posts(const face_look *look);
bool face_collect_posts(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer);

#endif
