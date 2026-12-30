#ifndef LIB_VIEW_ACTTABLE_SRC_ACTTABLE_INTERNAL_H
#define LIB_VIEW_ACTTABLE_SRC_ACTTABLE_INTERNAL_H

#include "lib/view/acttable/acttable.h"

__attribute__((warn_unused_result)) acttable_problem acttable_row_problem(const acttable_row *row);
__attribute__((warn_unused_result)) bool acttable_named(const char *name);

#endif
