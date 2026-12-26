#ifndef LIB_DS_SESSIONCAST_TESTS_SESSIONCAST_KIT_H
#define LIB_DS_SESSIONCAST_TESTS_SESSIONCAST_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/demand/demand.h"
#include "lib/ds/sessioncast/sessioncast.h"

enum { SESSIONCAST_KIT_ROWS = 256, SESSIONCAST_KIT_ROLE = 4, SESSIONCAST_KIT_MODEL = 9, SESSIONCAST_KIT_LINES = 300 };

void sessioncast_kit_begin(uint32_t capacity);
sessioncast_who sessioncast_kit_who(uint32_t lines);
sessioncast_figures sessioncast_kit_all(uint32_t value);
sessioncast_figures sessioncast_kit_only(uint32_t figure, uint32_t value);
bool sessioncast_kit_add(sessioncast_who who, sessioncast_figures used, bool stopped);
void sessioncast_kit_run(uint32_t lines, uint32_t value);
void sessioncast_kit_stop(uint32_t lines, uint32_t value);
sessioncast_answer sessioncast_kit_ask(sessioncast_who who, sessioncast_figures first);
sessioncast_forecast sessioncast_kit_time(uint32_t lines);
sessioncast_forecast sessioncast_kit_peak(uint32_t lines);
uint32_t sessioncast_kit_used_rows(void);
bool sessioncast_kit_outside_untouched(void);
uint32_t sessioncast_kit_plain_fit(const sessioncast_mix *mix);

#endif
