#ifndef TOOLS_HWWARN_SRC_HWWARN_PARTS_H
#define TOOLS_HWWARN_SRC_HWWARN_PARTS_H

#include "tools/hwwarn/hwwarn.h"

enum { HWWARN_SECOND_MS = 1000, HWWARN_HOUR_MS = 3600000, HWWARN_DAY_MS = 86400000 };

core_str_t hwwarn_next_line(core_str_t *rest);
uint32_t hwwarn_split(core_str_t line, core_str_t *words, uint32_t most);
uint32_t hwwarn_rules_read(core_str_t settings, core_str_t machine, hwwarn_rules *rules);
void hwwarn_follow(hwwarn *warn, core_str_t text);
hwwarn_code hwwarn_walk(hwwarn *warn);
bool hwwarn_wear_read(hwwarn *warn);
void hwwarn_say(hwwarn *warn);

#endif
