#ifndef TOOLS_LAKE_USAGE_AGAINST_TESTS_AGAINST_KIT_H
#define TOOLS_LAKE_USAGE_AGAINST_TESTS_AGAINST_KIT_H

#include <stdbool.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/lake/usage/against/usage_against.h"

enum { AGAINST_KIT_GROUPS = 16, AGAINST_KIT_FIRST_DAY = 20458 };

bool against_kit_start(void);
usage_against *against_kit_now(void);
simfs_t *against_kit_state(void);
bool against_kit_put(const char *name, const char *text);
const char *against_kit_table(void);

#endif
