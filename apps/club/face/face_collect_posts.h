#ifndef APPS_CLUB_FACE_FACE_COLLECT_POSTS_H
#define APPS_CLUB_FACE_FACE_COLLECT_POSTS_H

#include <stdbool.h>

#include "apps/club/face/face_collect_day.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"

__attribute__((warn_unused_result)) bool face_is_posts(const face_look *look);
__attribute__((warn_unused_result)) bool face_reads_posts(const face_day_from *from, const face_day_ask *ask);
__attribute__((warn_unused_result)) core_str_t face_posts_title(const face_day_from *from, const face_day_ask *ask, char room[POSTING_SHEETS_TITLE_BYTES]);
__attribute__((warn_unused_result)) bool face_posts_facts(const face_day_from *from, int64_t now_utc, posting_view_facts *facts);
__attribute__((warn_unused_result)) bool face_posts_refused(const posting_view_facts *facts, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool face_collect_posts(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer);

#endif
