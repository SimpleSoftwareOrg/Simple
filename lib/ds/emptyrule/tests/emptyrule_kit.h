#ifndef LIB_DS_EMPTYRULE_TESTS_EMPTYRULE_KIT_H
#define LIB_DS_EMPTYRULE_TESTS_EMPTYRULE_KIT_H

#include <stdint.h>

#include "lib/ds/emptyrule/emptyrule.h"

enum { EMPTYRULE_KIT_HOUR_MS = 3600000 };

__attribute__((warn_unused_result)) emptyrule_time emptyrule_kit_after(int64_t ms);
__attribute__((warn_unused_result)) emptyrule_question emptyrule_kit_question(const emptyrule_need *needs, uint32_t count);

#endif
