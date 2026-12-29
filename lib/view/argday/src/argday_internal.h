#ifndef LIB_VIEW_ARGDAY_SRC_ARGDAY_INTERNAL_H
#define LIB_VIEW_ARGDAY_SRC_ARGDAY_INTERNAL_H

#include "lib/view/argday/argday.h"

__attribute__((warn_unused_result)) args_rc argday_text(args_reader *reader, const args_field *field, const void *value, core_str_t *text);
__attribute__((warn_unused_result)) args_rc argday_refuse(args_reader *reader, const char *text);
__attribute__((warn_unused_result)) const char *argday_bad(const args_field *field);

#endif
