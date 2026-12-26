#ifndef APPS_CLUB_FACE_FACE_COLLECT_POSTS_H
#define APPS_CLUB_FACE_FACE_COLLECT_POSTS_H

#include <stdbool.h>

#include "apps/club/face/face_collect_day.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"

bool face_is_posts(const face_look *look);
bool face_reads_posts(const face_day_from *from, const face_day_ask *ask);
core_str_t face_posts_title(const face_day_from *from, const face_day_ask *ask, char room[POSTING_SHEETS_TITLE_BYTES]);
bool face_collect_posts(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer);

#endif
