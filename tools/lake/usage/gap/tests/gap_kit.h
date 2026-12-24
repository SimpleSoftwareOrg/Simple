#ifndef TOOLS_LAKE_USAGE_GAP_TESTS_GAP_KIT_H
#define TOOLS_LAKE_USAGE_GAP_TESTS_GAP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/lake/usage/gap/usage_gap.h"

enum { KIT_MINUTE_MS = 60000, KIT_HOUR_MS = 3600000, KIT_DAY_MS = 86400000, KIT_POINT = 10000 };

bool gap_kit_start(int64_t now_after_ms);
usage_gaps *gap_kit_now(void);
simfs_t *gap_kit_state(void);
void gap_kit_answer(const char *account, const char *session, int64_t after_ms);
void gap_kit_file_answer(const char *account, int64_t after_ms);
void gap_kit_limit(const char *account, const char *window, int64_t after_ms, uint32_t used_ppm);
void gap_kit_shareless(const char *account, bool refused, int64_t after_ms);
bool gap_kit_put(const char *name, const char *text);
usage_gaps_rc gap_kit_run(void);
const char *gap_kit_table(void);

#endif
