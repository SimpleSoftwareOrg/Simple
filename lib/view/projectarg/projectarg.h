#ifndef LIB_VIEW_PROJECTARG_PROJECTARG_H
#define LIB_VIEW_PROJECTARG_PROJECTARG_H

#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/view/args/args.h"

enum { PROJECTARG_FIRST = 1, PROJECTARG_MOST = 999 };

enum { PROJECTARG_TOOL_HOLD = 13, PROJECTARG_TOOL_OPEN = 14 };

extern const char projectarg_name[];

__attribute__((warn_unused_result)) uint32_t projectarg_number(args_reader *reader, const project_book *projects);
__attribute__((warn_unused_result)) const project_row *projectarg_read(args_reader *reader, const project_book *projects, uint32_t *project);
void projectarg_unknown(args_reader *reader, const project_book *projects);
void projectarg_put(core_buf_t *text, const project_row *row);

#endif
