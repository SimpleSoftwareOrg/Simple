#ifndef SYSTEMS_POSTING_EDITORIAL_SHORT_TITLE_SHORT_TITLE_H
#define SYSTEMS_POSTING_EDITORIAL_SHORT_TITLE_SHORT_TITLE_H

#include "lib/base/core/str.h"

enum { SHORT_TITLE_BYTES = 90 };

__attribute__((warn_unused_result)) core_str_t short_title(core_str_t title, char room[SHORT_TITLE_BYTES]);

#endif
