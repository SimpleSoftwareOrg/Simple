#ifndef SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_DIRECT_H
#define SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

__attribute__((warn_unused_result)) evplan_rc direct_open(evwire_report *report);
void payreq_direct_reset(void);
__attribute__((warn_unused_result)) const evplan *direct_plan(void);
__attribute__((warn_unused_result)) const evplan_instance *payreq_direct_instance(void);
__attribute__((warn_unused_result)) payreq_state *direct_payreq(void);
__attribute__((warn_unused_result)) money_bank_bank *payreq_direct_bank(void);
__attribute__((warn_unused_result)) money_invoices_slice *payreq_direct_invoices(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *direct_ledger(void);
__attribute__((warn_unused_result)) money_sales_shared_sales *payreq_direct_sales(void);

__attribute__((warn_unused_result)) bool payreq_direct_handle(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) bool direct_ask(const bank_payreq_request *request, const char *reason);
__attribute__((warn_unused_result)) uint32_t payreq_direct_count(uint16_t kind);
__attribute__((warn_unused_result)) bool payreq_direct_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool payreq_direct_sound(void);
__attribute__((warn_unused_result)) uint32_t payreq_direct_total(void);
void payreq_direct_drop_reads(bool dropped);
__attribute__((warn_unused_result)) bool direct_answered(bank_answered_requests *answered);
__attribute__((warn_unused_result)) bool direct_refused_with(uint8_t reason);

#endif
