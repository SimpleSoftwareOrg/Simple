#ifndef SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_BENCH_H
#define SYSTEMS_VENUE_SHARED_VENUE_CALENDAR_TESTS_VENUE_CALENDAR_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

__attribute__((warn_unused_result)) bool calendar_bench_open(void);
__attribute__((warn_unused_result)) bool calendar_bench_refold(void);
__attribute__((warn_unused_result)) const venue_calendar_calendar *calendar_bench_calendar(void);
__attribute__((warn_unused_result)) venue_calendar_calendar *bench_calendar_to_change(void);
__attribute__((warn_unused_result)) evtest_rc venue_calendar_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);

void calendar_bench_id(uint8_t identity[16], uint32_t number);
void venue_calendar_bench_series_id(uint8_t identity[16], uint32_t number);
__attribute__((warn_unused_result)) calendar_event_set calendar_bench_core(uint32_t number, int64_t start, int64_t end, uint8_t brand);
__attribute__((warn_unused_result)) bool bench_set_event(const calendar_event_set *core);
__attribute__((warn_unused_result)) bool calendar_bench_add_event(uint32_t number, int64_t start, int64_t end);
__attribute__((warn_unused_result)) bool calendar_bench_text(uint16_t kind, uint32_t number, const char *text);
__attribute__((warn_unused_result)) bool bench_text_of(uint16_t kind, unsigned number, const char *text, uint32_t bytes);
__attribute__((warn_unused_result)) bool bench_brand(uint8_t brand, const char *name, const char *url);
__attribute__((warn_unused_result)) bool bench_remove_event(unsigned number);
__attribute__((warn_unused_result)) bool calendar_bench_rejected(uint32_t number, uint8_t reason);
__attribute__((warn_unused_result)) bool bench_event_series(unsigned event, unsigned series);
__attribute__((warn_unused_result)) bool venue_calendar_bench_series(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool bench_series_of(unsigned number, const char *name, uint32_t bytes);
__attribute__((warn_unused_result)) bool bench_remove_series(unsigned number);
__attribute__((warn_unused_result)) bool bench_fill_events(unsigned count);
__attribute__((warn_unused_result)) const venue_calendar_entry *venue_calendar_bench_entry(uint32_t number);
__attribute__((warn_unused_result)) unsigned bench_number_of(const venue_calendar_entry *entry);

#endif
