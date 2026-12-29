#ifndef LIB_VIEW_ARGS_SRC_ARGS_INTERNAL_H
#define LIB_VIEW_ARGS_SRC_ARGS_INTERNAL_H

#include "lib/view/args/args.h"

__attribute__((warn_unused_result)) bool args_can_read(const args_reader *reader);
void args_put_cstr(core_buf_t *text, const char *literal);
__attribute__((warn_unused_result)) args_rc args_refuse(args_reader *reader, const char *text);

#endif
