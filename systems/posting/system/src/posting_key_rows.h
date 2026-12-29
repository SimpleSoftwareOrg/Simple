#ifndef SYSTEMS_POSTING_SYSTEM_SRC_POSTING_KEY_ROWS_H
#define SYSTEMS_POSTING_SYSTEM_SRC_POSTING_KEY_ROWS_H

#include <stdbool.h>

#include "lib/base/core/buf.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/system/posting_system.h"

__attribute__((warn_unused_result)) bool posting_key_write(const posting_key_ask *ask, const editorial_rule_zone_set *zone, core_buf_t *text);

#endif
