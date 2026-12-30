#ifndef LIB_DS_RELLINE_SRC_RELLINE_INTERNAL_H
#define LIB_DS_RELLINE_SRC_RELLINE_INTERNAL_H

#include <stdbool.h>

#include "lib/ds/relline/relline.h"

__attribute__((warn_unused_result)) bool relline_holds(const relline_release *release, const relline_change *change);

#endif
