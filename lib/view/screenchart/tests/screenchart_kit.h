#ifndef LIB_VIEW_SCREENCHART_TESTS_SCREENCHART_KIT_H
#define LIB_VIEW_SCREENCHART_TESTS_SCREENCHART_KIT_H

#include "lib/view/screenchart/screenchart.h"

__attribute__((warn_unused_result)) const char *screenchart_kit_parts(const char *name, bool told);
__attribute__((warn_unused_result)) const char *screenchart_kit_row(const char *row, bool told);
__attribute__((warn_unused_result)) const screenchart_out *screenchart_kit_out(void);
void screenchart_kit_closed(uint32_t classes);
void screenchart_kit_today(const char *today);

#endif
