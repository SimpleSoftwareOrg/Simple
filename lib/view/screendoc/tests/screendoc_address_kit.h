#ifndef LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_ADDRESS_KIT_H
#define LIB_VIEW_SCREENDOC_TESTS_SCREENDOC_ADDRESS_KIT_H

#include "lib/view/screendoc/screendoc.h"

extern const screendoc_rules screendoc_kit_address_rules;

__attribute__((warn_unused_result)) const char *screendoc_kit_source(const screendoc_rules *rules, const char *given);
__attribute__((warn_unused_result)) const char *screendoc_kit_shown(const screendoc_rules *rules, const char *column);
__attribute__((warn_unused_result)) const char *screendoc_kit_button(const screendoc_rules *rules, const char *event);

#endif
