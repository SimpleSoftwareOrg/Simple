#ifndef SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_DIRECT_H
#define SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "systems/money/invoices/watch/tests/watch_bench.h"

enum { DIRECT_RAISE = EV_SCOPE_SLOT * EV_SCOPE_KINDS };

__attribute__((warn_unused_result)) evplan_rc watch_direct_open(evwire_report *report);
void watch_direct_reset(void);
__attribute__((warn_unused_result)) const evplan_instance *watch_direct_instance(void);
__attribute__((warn_unused_result)) watch_state *direct_watch(void);
__attribute__((warn_unused_result)) money_invoices_slice *watch_direct_invoices(void);
__attribute__((warn_unused_result)) money_bank_bank *watch_direct_bank(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *watch_direct_ledger(void);

__attribute__((warn_unused_result)) bool watch_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) bool watch_direct_tick(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t watch_direct_count(uint16_t kind);
__attribute__((warn_unused_result)) bool watch_direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool watch_direct_sound(void);
__attribute__((warn_unused_result)) uint32_t watch_direct_total(void);
void watch_direct_drop_reads(bool dropped);

#endif
