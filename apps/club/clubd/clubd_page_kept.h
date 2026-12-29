#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_KEPT_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_KEPT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/face_collect_day.h"
#include "lib/view/pageblocks/pageblocks.h"

enum { CLUBD_PAGE_KEPT_WORD = 16 };

typedef struct clubd_page_kept {
    const face_look *look;
    uint32_t bytes;
    uint32_t absent;
    char word[CLUBD_PAGE_KEPT_WORD];
    unsigned char place[PAGEBLOCKS_ANSWER_BYTES];
} clubd_page_kept;

__attribute__((warn_unused_result)) bool clubd_page_kept_collect(clubd_page_kept *kept, const face_day_from *from, const face_day_ask *ask,
                                                                       face_day_answer *answer);
void clubd_page_kept_drop(clubd_page_kept *kept);

#endif
