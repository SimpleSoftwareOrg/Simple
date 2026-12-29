#ifndef APPS_CLUB_FACE_PAGES_H
#define APPS_CLUB_FACE_PAGES_H

#include "lib/view/screenblock/screenblock_drawn.h"
#include "lib/view/screendoc/screendoc.h"

enum {
    CLUB_AREA_TONIGHT = 0, CLUB_AREA_NIGHTS, CLUB_AREA_SHIFTS, CLUB_AREA_MONEY, CLUB_AREA_BAR, CLUB_AREA_KNOWHOW, CLUB_AREA_POSTS, CLUB_AREAS
};

typedef struct club_area {
    const char *page;
    const char *icon;
} club_area;

extern const club_area club_areas[CLUB_AREAS];
extern const screendoc_rules club_documents;
extern const screenblock_need club_class_needs[SCREENBLOCK_CLASSES];
extern const char *const club_class_words[SCREENBLOCK_CLASSES];

#endif
