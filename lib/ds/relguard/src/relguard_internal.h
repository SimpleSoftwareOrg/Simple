#ifndef LIB_DS_RELGUARD_SRC_RELGUARD_INTERNAL_H
#define LIB_DS_RELGUARD_SRC_RELGUARD_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/relguard/relguard.h"

enum { RELGUARD_HUNDRED = 100 };

uint64_t relguard_scaled(uint64_t value, uint32_t factor);
void relguard_times_add(relguard_times *times, uint32_t last, uint64_t time_ns);
uint64_t relguard_times_middle(const relguard_times *times);
uint64_t relguard_times_largest(const relguard_times *times);

const relguard_figure *relguard_find(const relguard *guard, const char *name);
relguard_figure *relguard_enter(relguard *guard, const char *name);
bool relguard_figure_add(relguard *guard, const relguard_row *row);
uint32_t relguard_smaller_total(const relguard_figure *figure);
uint64_t relguard_share_reaches(const relguard_figure *figure, uint32_t factor);
bool relguard_beyond_chance(const relguard_figure *figure, uint64_t cases, uint32_t apart);
uint64_t relguard_stops_from(const relguard *guard, const relguard_figure *figure);
bool relguard_figure_stops(const relguard *guard, const relguard_figure *figure);

#endif
