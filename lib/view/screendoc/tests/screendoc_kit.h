#ifndef LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_KIT_H
#define LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_KIT_H

#include "lib/view/screendoc/screendoc.h"

typedef struct screendoc_kit_edit {
    const char *old;
    const char *fresh;
} screendoc_kit_edit;

typedef struct screendoc_kit_shape {
    const char *pattern;
    const char *name;
    const char *first;
    const char *second;
} screendoc_kit_shape;

extern const screendoc_rules screendoc_kit_rules;

__attribute__((warn_unused_result)) const char *screendoc_kit_edited(const char *document, screendoc_kit_edit edit);
__attribute__((warn_unused_result)) const char *screendoc_kit_joined(const char *first, const char *second, const char *third);
__attribute__((warn_unused_result)) const char *screendoc_kit_repeated(const char *unit, uint32_t count);
__attribute__((warn_unused_result)) const char *screendoc_kit_sum(void);
__attribute__((warn_unused_result)) const char *screendoc_kit_heavy(uint32_t texts);
__attribute__((warn_unused_result)) const char *screendoc_kit_shaped(const screendoc_kit_shape *shapes, size_t count);
__attribute__((warn_unused_result)) const char *screendoc_kit_small(const char *sources, const char *parts);
__attribute__((warn_unused_result)) const char *screendoc_kit_reasons(const char *document, const char *screen);
__attribute__((warn_unused_result)) const char *screendoc_kit_judged(const screendoc_rules *rules, const char *document, const char *screen);
__attribute__((warn_unused_result)) screendoc *screendoc_kit_read(void);
__attribute__((warn_unused_result)) screendoc_feed screendoc_kit_feed(const char *data);
__attribute__((warn_unused_result)) bool screendoc_kit_broke(const char *said);
__attribute__((warn_unused_result)) bool screendoc_kit_holds(const char *text, const char *part);

#endif
