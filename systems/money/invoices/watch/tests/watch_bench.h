#ifndef SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_BENCH_H
#define SYSTEMS_MONEY_INVOICES_WATCH_TESTS_WATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/money/catalog/money_catalog.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/invoices/watch/watch.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_NOW_S = 1781000000,
    BENCH_DAY_S = 86400,
    BENCH_GROSS = 43737,
    BENCH_NET = 36448,
    BENCH_VAT = 7289,
    BENCH_AMOUNT = 24580,
    BENCH_OTHER_KIND = 0x0C01
};

typedef struct bench_words {
    const char *supplier;
    const char *number;
    const char *vat_no;
    const char *eik;
} bench_words;

extern const char watch_bench_number[];

__attribute__((warn_unused_result)) bool watch_bench_open(void);
__attribute__((warn_unused_result)) clockwake_need watch_bench_need(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t watch_bench_bound_kind(uint16_t bind);
void watch_bench_time(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t watch_bench_lift_count(void);
__attribute__((warn_unused_result)) evtest_rc watch_bench_lift(uint16_t index, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc watch_bench_start(int64_t time_us);
__attribute__((warn_unused_result)) evtest_kit *watch_bench_kit(void);
void watch_bench_refusing(bool value);
__attribute__((warn_unused_result)) const watch_raises *watch_bench_raises(void);
__attribute__((warn_unused_result)) const money_invoices_slice *watch_bench_invoices(void);

__attribute__((warn_unused_result)) money_bank_bank *watch_bench_world_bank(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *bench_world_ledger(void);
__attribute__((warn_unused_result)) money_invoices_slice *bench_world_invoices(void);
__attribute__((warn_unused_result)) evtest_rc watch_bench_preset_bank(void);
__attribute__((warn_unused_result)) evtest_rc bench_preset_ledger(void);
__attribute__((warn_unused_result)) evtest_rc bench_preset_invoices(void);
__attribute__((warn_unused_result)) evtest_rc bench_preset_raises(const watch_raises *raises);
void watch_bench_put_request(uint32_t request, uint8_t status);
void bench_put_entry(uint32_t entry, bool voided);

__attribute__((warn_unused_result)) int64_t watch_bench_us(int64_t seconds);
__attribute__((warn_unused_result)) int32_t watch_bench_today(void);
__attribute__((warn_unused_result)) int32_t bench_due(void);
__attribute__((warn_unused_result)) int64_t bench_day_start(int32_t day);
__attribute__((warn_unused_result)) bench_words bench_words_of(void);
__attribute__((warn_unused_result)) invoices_reading_set watch_bench_reading(uint32_t invoice, int32_t issued_day, int32_t due_day);

__attribute__((warn_unused_result)) uint32_t bench_add_at(int64_t seen_s);
__attribute__((warn_unused_result)) uint32_t watch_bench_add(void);
__attribute__((warn_unused_result)) bool watch_bench_read(const invoices_reading_set *reading, const bench_words *words);
__attribute__((warn_unused_result)) uint32_t watch_bench_invoice(int32_t issued_day, int32_t due_day);
__attribute__((warn_unused_result)) uint32_t bench_overdue(void);
__attribute__((warn_unused_result)) bool watch_bench_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);
void bench_put_overdue(money_invoices_slice *slice, uint32_t invoice);

__attribute__((warn_unused_result)) evtest_rc watch_bench_step_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc watch_bench_tick(int64_t now_s);
__attribute__((warn_unused_result)) bool bench_open_raised(void);
__attribute__((warn_unused_result)) uint32_t bench_tick_open(int64_t now_s);
__attribute__((warn_unused_result)) evtest_rc watch_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored);
__attribute__((warn_unused_result)) evtest_rc watch_bench_opened(uint16_t kind, uint32_t invoice);
__attribute__((warn_unused_result)) evtest_rc watch_bench_rejected(uint16_t kind, uint32_t invoice);
__attribute__((warn_unused_result)) evtest_rc watch_bench_fold_raise(uint16_t kind, uint32_t invoice);
__attribute__((warn_unused_result)) evtest_rc watch_bench_refusal(uint64_t origin_seq, uint16_t origin_system);

__attribute__((warn_unused_result)) uint32_t watch_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool watch_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint64_t watch_bench_seq_of(uint16_t kind);
__attribute__((warn_unused_result)) bool watch_bench_raised(notify_raise *raise, core_str_t *title);
__attribute__((warn_unused_result)) bool bench_raised_about(uint32_t invoice);
__attribute__((warn_unused_result)) bool watch_bench_titled(const char *expected);
__attribute__((warn_unused_result)) bool watch_bench_is(core_str_t value, const char *expected);
__attribute__((warn_unused_result)) bool bench_only_refused_about(uint32_t invoice);

#endif
