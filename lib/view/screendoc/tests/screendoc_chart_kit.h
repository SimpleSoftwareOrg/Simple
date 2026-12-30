#ifndef LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_CHART_KIT_H
#define LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_CHART_KIT_H

#include "lib/view/screendoc/screendoc.h"

extern const screendoc_rules screendoc_chart_kit_rules;
extern const char screendoc_chart_kit_parts[];

__attribute__((warn_unused_result)) const char *screendoc_chart_kit_judged(const char *parts);
__attribute__((warn_unused_result)) const char *screendoc_chart_kit_listed(const char *parts);
__attribute__((warn_unused_result)) const char *screendoc_chart_kit_many(uint32_t charts, uint32_t series, const char *label);
__attribute__((warn_unused_result)) const screendoc *screendoc_chart_kit_read(void);

#endif
