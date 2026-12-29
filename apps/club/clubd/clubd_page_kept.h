#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_KEPT_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_KEPT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/club/face/face_collect_day.h"
#include "lib/view/pageblocks/pageblocks.h"

enum { CLUBD_PAGE_KEPT_WORD = 16 };

typedef struct clubd_page_kept_read {
    const face_day_from *from;
    const face_day_ask *ask;
    uint64_t events;
    uint32_t homes;
    uint32_t reserved;
} clubd_page_kept_read;

typedef struct clubd_page_kept {
    const face_look *look;
    uint64_t events;
    int64_t now_utc;
    uint32_t homes;
    bool costs;
    uint8_t reserved[3];
    uint32_t bytes;
    uint32_t absent;
    char word[CLUBD_PAGE_KEPT_WORD];
    unsigned char place[PAGEBLOCKS_ANSWER_BYTES];
} clubd_page_kept;

__attribute__((warn_unused_result)) bool clubd_page_kept_collect(clubd_page_kept *kept, const clubd_page_kept_read *read, face_day_answer *answer);

#endif
