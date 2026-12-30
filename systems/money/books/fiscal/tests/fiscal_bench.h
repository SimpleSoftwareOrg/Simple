#ifndef SYSTEMS_MONEY_BOOKS_FISCAL_TESTS_FISCAL_BENCH_H
#define SYSTEMS_MONEY_BOOKS_FISCAL_TESTS_FISCAL_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/fiscal/fiscal.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 5,
    BENCH_TOOL = 13,
    BENCH_PERSON = 41,
    BENCH_RECORDS = 8,
    BENCH_RECORD_BYTES = 256,
    BENCH_NO_KIND = 0xFFFF,
    BENCH_NOTHING = 100,
    BENCH_ACCEPTED = 101,
    BENCH_ODD = 102,
    BENCH_STEP_FAILED = 103,
    BENCH_LEVA = 975,
    BENCH_POS_REGISTER = 2,
    BENCH_FILE_BASE = 1400,
    BENCH_EVENING_S = 36000,
    BENCH_AFTER_MIDNIGHT_S = 50400,
    BENCH_MICROS = 1000000
};

typedef struct bench_spec {
    const char *label;
    const char *serial;
    uint8_t register_kind;
    uint8_t mirror;
    int32_t from_day;
} bench_spec;

typedef struct bench_where {
    uint8_t device;
    uint8_t source;
    int32_t month_day;
} bench_where;

typedef struct bench_record {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

__attribute__((warn_unused_result)) bool fiscal_bench_open(void);
__attribute__((warn_unused_result)) bool fiscal_bench_open_direct(void);
__attribute__((warn_unused_result)) bool fiscal_bench_direct(void);
__attribute__((warn_unused_result)) evtest_kit *fiscal_bench_kit(void);
__attribute__((warn_unused_result)) const fiscal_book *fiscal_bench_book(void);
__attribute__((warn_unused_result)) bool fiscal_bench_preset(const fiscal_book *image);
void fiscal_bench_refusing(bool value);
void bench_bookless(bool value);
void fiscal_bench_at(int64_t time_us);
__attribute__((warn_unused_result)) int64_t bench_now_us(void);

__attribute__((warn_unused_result)) evtest_rc fiscal_bench_send(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool fiscal_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool fiscal_bench_refold_same(void);

__attribute__((warn_unused_result)) uint32_t fiscal_bench_outputs(void);
__attribute__((warn_unused_result)) bool fiscal_bench_output_at(uint32_t index, bench_record *record);
__attribute__((warn_unused_result)) uint16_t fiscal_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) books_answered fiscal_bench_answered(void);
__attribute__((warn_unused_result)) books_fiscal_rejected fiscal_bench_rejected(void);
__attribute__((warn_unused_result)) bool fiscal_bench_answer_is(uint8_t outcome, uint8_t reason);

__attribute__((warn_unused_result)) int32_t bench_month(const char *text);
__attribute__((warn_unused_result)) int32_t fiscal_bench_day(const char *text);
void fiscal_bench_text(char *field, size_t capacity, uint8_t *length, const char *text);
__attribute__((warn_unused_result)) books_fiscal_device_set bench_device(const bench_spec *spec);
__attribute__((warn_unused_result)) bench_where bench_at_month(uint8_t device, int32_t month_day, uint8_t source);
__attribute__((warn_unused_result)) books_fiscal_report_set bench_payments(bench_where where, int64_t cash, int64_t card);
__attribute__((warn_unused_result)) books_fiscal_report_set bench_vat(bench_where where, int64_t group_a, int64_t group_b);
void bench_z(books_fiscal_report_set *report, uint32_t first_z, uint32_t last_z, uint8_t z_count);
__attribute__((warn_unused_result)) fiscal_key fiscal_bench_key(uint8_t device, uint8_t kind, int32_t month_day, uint8_t source);
__attribute__((warn_unused_result)) const books_fiscal_report_set *fiscal_bench_report(const fiscal_key *key);

__attribute__((warn_unused_result)) call_request fiscal_bench_call(void);
__attribute__((warn_unused_result)) books_monthend_set_device bench_set_request(const books_fiscal_device_set *device);
__attribute__((warn_unused_result)) books_monthend_submit_fiscal_report bench_submit_request(const books_fiscal_report_set *report);
__attribute__((warn_unused_result)) uint8_t bench_device_outcome(const books_fiscal_device_set *device);
__attribute__((warn_unused_result)) uint8_t bench_report_outcome(const books_fiscal_report_set *report);
__attribute__((warn_unused_result)) bool bench_add_device(const books_fiscal_device_set *device);
__attribute__((warn_unused_result)) bool bench_put_report(const books_fiscal_report_set *report);
__attribute__((warn_unused_result)) bool bench_close_month(int32_t month_first);
__attribute__((warn_unused_result)) bool fiscal_bench_reopen_month(int32_t month_first);

__attribute__((warn_unused_result)) money_sales_shared_sales *fiscal_bench_sales(void);
void bench_sales_reset(void);
__attribute__((warn_unused_result)) money_sales_receipt fiscal_bench_sale(uint32_t receipt, int32_t night, uint8_t reg, int32_t card_cents);
void fiscal_bench_sale_at(money_sales_receipt *sale, int64_t after_start_s);
__attribute__((warn_unused_result)) bool bench_put_sale(const money_sales_receipt *receipt);

#endif
