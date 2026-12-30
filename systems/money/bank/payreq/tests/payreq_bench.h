#ifndef SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_BENCH_H
#define SYSTEMS_MONEY_BANK_PAYREQ_TESTS_PAYREQ_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/bank/payreq/payreq.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_PERSON = 7,
    BENCH_NOW_S = 1781000000,
    BENCH_DAY_S = 86400,
    BENCH_AMOUNT = 24580,
    BENCH_RECORD_BYTES = 352
};

extern const char bench_iban_bg[];
extern const char bench_iban_de[];
extern const char bench_iban_nl[];
extern const char bench_iban_longest[];
extern const char payreq_bench_reason[];

__attribute__((warn_unused_result)) bool payreq_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *payreq_bench_kit(void);
__attribute__((warn_unused_result)) bool payreq_bench_book_same(const payreq_raises *kept);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_kit_step(const evtest_event *event);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_start(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t payreq_bench_sales_kind(uint16_t bind);
__attribute__((warn_unused_result)) clockwake_need payreq_bench_need(int64_t time_us);
void payreq_bench_refusing(bool value);
__attribute__((warn_unused_result)) const payreq_raises *payreq_bench_raises(void);
__attribute__((warn_unused_result)) const payreq_reasons *bench_reasons(void);
__attribute__((warn_unused_result)) const money_bank_bank *bench_bank(void);
__attribute__((warn_unused_result)) const ev_module *bench_variant(void);

__attribute__((warn_unused_result)) money_invoices_slice *payreq_bench_invoices(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *payreq_bench_ledger(void);
__attribute__((warn_unused_result)) money_sales_shared_sales *payreq_bench_sales(void);
__attribute__((warn_unused_result)) money_bank_bank *bench_world_bank(void);
__attribute__((warn_unused_result)) evtest_rc bench_preset_bank(void);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_preset_invoices(void);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_preset_ledger(void);
__attribute__((warn_unused_result)) evtest_rc bench_preset_sales(void);

void bench_put_invoice(money_invoices_slice *slice, uint32_t invoice, uint8_t kind);
void bench_put_unread(money_invoices_slice *slice, uint32_t invoice);
void bench_link_invoice(money_invoices_slice *slice, uint32_t invoice, uint8_t paid_by, uint32_t paid_ref);
void payreq_bench_put_entry(money_ledger_shared_ledger *ledger, uint32_t entry, bool voided);
void bench_put_request(money_bank_bank *bank, uint32_t request, uint8_t status);
void bench_put_viva(money_bank_bank *bank, int32_t night, int64_t amount_cents);
void bench_put_fiscal(money_sales_shared_sales *sales, int32_t night, int64_t card_cents);
void bench_take_up_to(money_bank_bank *bank, money_sales_shared_sales *sales, int64_t utc);

__attribute__((warn_unused_result)) int64_t bench_us(int64_t seconds);
__attribute__((warn_unused_result)) int32_t payreq_bench_today(void);
__attribute__((warn_unused_result)) int32_t bench_tonight(int64_t now_s);
__attribute__((warn_unused_result)) int64_t bench_night_start(int32_t night);
__attribute__((warn_unused_result)) int64_t payreq_bench_day_start(int32_t day);
__attribute__((warn_unused_result)) call_request payreq_bench_call(void);
__attribute__((warn_unused_result)) bank_payreq_request payreq_bench_request(int32_t amount_cents, int32_t due_day, const char *iban);
__attribute__((warn_unused_result)) uint32_t bench_pack_request(const bank_payreq_request *request, const char *reason, unsigned char *out);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_ask(const bank_payreq_request *request, const char *reason, bool stored);
__attribute__((warn_unused_result)) evtest_rc bench_ask_at(const bank_payreq_request *request, const char *reason, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t bench_open_due(int32_t due_day);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_mark(uint32_t request, int32_t paid_day, bool stored);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_cancel(uint32_t request, bool stored);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_step_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) uint16_t payreq_bench_lift_count(void);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_lift(uint16_t index, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_tick(int64_t now_s);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored);
__attribute__((warn_unused_result)) evtest_rc bench_opened(uint16_t kind, uint32_t subject);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_rejected(uint16_t kind, uint32_t subject);
__attribute__((warn_unused_result)) evtest_rc payreq_bench_fold_raise(uint16_t kind, uint32_t subject);

__attribute__((warn_unused_result)) uint32_t payreq_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool payreq_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint64_t payreq_bench_seq_of(uint16_t kind);
__attribute__((warn_unused_result)) bool payreq_bench_answered(bank_answered_requests *answered);
__attribute__((warn_unused_result)) bool payreq_bench_refused_with(uint8_t reason);
__attribute__((warn_unused_result)) bool bench_added_as(uint32_t request);
__attribute__((warn_unused_result)) bool bench_raised(notify_raise *raise, core_str_t *title);
__attribute__((warn_unused_result)) bool payreq_bench_raised_about(uint16_t kind, uint32_t subject);
__attribute__((warn_unused_result)) bool payreq_bench_titled(const char *expected);
__attribute__((warn_unused_result)) bool payreq_bench_is(core_str_t value, const char *expected);

#endif
