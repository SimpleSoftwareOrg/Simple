#ifndef LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_KIT_H
#define LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_KIT_H

#include "lib/view/screendoc/screendoc.h"

typedef struct screendoc_kit_edit {
    const char *old;
    const char *fresh;
} screendoc_kit_edit;

extern const screendoc_rules screendoc_kit_rules;
extern const screendoc_rules screendoc_kit_pace_rules;

const char *screendoc_kit_edited(const char *document, screendoc_kit_edit edit);
const char *screendoc_kit_joined(const char *first, const char *second, const char *third);
const char *screendoc_kit_repeated(const char *unit, uint32_t count);
const char *screendoc_kit_small(const char *sources, const char *parts);
const char *screendoc_kit_reasons(const char *document, const char *screen);
const char *screendoc_kit_judged(const screendoc_rules *rules, const char *document, const char *screen);
screendoc *screendoc_kit_read(void);
screendoc_feed screendoc_kit_feed(const char *data);
bool screendoc_kit_broke(const char *said);
bool screendoc_kit_holds(const char *text, const char *part);

#endif
