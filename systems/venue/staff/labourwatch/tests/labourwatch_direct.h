#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_DIRECT_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { DIRECT_RAISE_SLOT = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

__attribute__((warn_unused_result)) evplan_rc labourwatch_direct_open(evwire_report *report);
void labourwatch_direct_reset(void);
__attribute__((warn_unused_result)) const evplan_instance *direct_instance(void);
__attribute__((warn_unused_result)) labourwatch_raises *direct_raises(void);
__attribute__((warn_unused_result)) contracts_book *direct_book(void);
__attribute__((warn_unused_result)) shifts_roster *direct_roster(void);
__attribute__((warn_unused_result)) venue_calendar_calendar *direct_calendar(void);
__attribute__((warn_unused_result)) venue_money_money *direct_money(void);
__attribute__((warn_unused_result)) venue_people_people *direct_people(void);

__attribute__((warn_unused_result)) bool labourwatch_direct_fold(const ev_module *module, uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) int64_t direct_fold_time_us(void);
__attribute__((warn_unused_result)) bool direct_fold_seq(uint16_t kind, const void *payload, uint32_t bytes, uint64_t seq);
__attribute__((warn_unused_result)) bool labourwatch_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t labourwatch_direct_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t labourwatch_direct_total(void);
__attribute__((warn_unused_result)) bool direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool labourwatch_direct_sound(void);

#endif
