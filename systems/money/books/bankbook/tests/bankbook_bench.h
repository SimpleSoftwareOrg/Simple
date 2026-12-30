#ifndef SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_BENCH_H
#define SYSTEMS_MONEY_BOOKS_BANKBOOK_TESTS_BANKBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/bankbook/bankbook.h"

enum {
    BENCH_SYSTEM = 2,
    BENCH_SLOT = 5,
    BENCH_PERSON = 51,
    BENCH_TOOL = 2,
    BENCH_EUR = 978,
    BENCH_BGN = 975,
    BENCH_USD = 840,
    BENCH_RECORD_BYTES = 20480,
    BENCH_RECORDS = 104,
    BENCH_NOTHING = 100,
    BENCH_ACCEPTED = 101,
    BENCH_ODD = 102,
    BENCH_MICROS = 1000000,
    BENCH_KIND_IN = 3,
    BENCH_KIND_OUT = 4,
    BENCH_KIND_FEE = 2
};

typedef struct bench_record {
    uint16_t kind;
    uint32_t length;
    _Alignas(8) unsigned char bytes[BENCH_RECORD_BYTES];
} bench_record;

typedef struct bench_balance {
    int64_t opening_cents;
    int64_t closing_cents;
} bench_balance;

typedef struct bench_batch {
    books_submit_lines head;
    books_line_put lines[BOOKS_SUBMIT_LINES_MAX];
} bench_batch;

__attribute__((warn_unused_result)) bool bankbook_bench_open(void);
__attribute__((warn_unused_result)) bool bankbook_bench_open_direct(void);
__attribute__((warn_unused_result)) bool bankbook_bench_direct(void);
__attribute__((warn_unused_result)) evtest_kit *bankbook_bench_kit(void);
__attribute__((warn_unused_result)) const bankbook_book *bankbook_bench_book(void);
__attribute__((warn_unused_result)) bankbook_book *bankbook_bench_image(void);
__attribute__((warn_unused_result)) bool bankbook_bench_preset_image(void);
void bankbook_bench_at(int64_t time_us);
__attribute__((warn_unused_result)) int64_t bankbook_bench_time(void);

__attribute__((warn_unused_result)) evtest_rc bankbook_bench_send(const bench_record *record);
__attribute__((warn_unused_result)) evtest_rc bankbook_bench_fold(const bench_record *record, bool stored);
__attribute__((warn_unused_result)) uint32_t bankbook_bench_outputs(void);
__attribute__((warn_unused_result)) bool bankbook_bench_output_at(uint32_t index, bench_record *record);
__attribute__((warn_unused_result)) uint16_t bankbook_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) uint32_t bankbook_bench_count_of(uint16_t kind);
__attribute__((warn_unused_result)) bool bench_last_of(uint16_t kind, bench_record *record);
__attribute__((warn_unused_result)) bool bankbook_bench_caused_by_the_request(void);

__attribute__((warn_unused_result)) int32_t bench_day(const char *text);
__attribute__((warn_unused_result)) call_request bankbook_bench_call(void);
void bench_ref(uint32_t seed, uint8_t *ref);
__attribute__((warn_unused_result)) books_set_account bench_account(const char *label, uint16_t currency, int32_t opened_day);
__attribute__((warn_unused_result)) books_set_account bankbook_bench_change(uint8_t account, uint8_t given);
void bench_label(books_set_account *request, const char *label);
__attribute__((warn_unused_result)) books_submit_statement bench_statement(uint8_t account, int32_t from_day, int32_t to_day, bench_balance balance);
void bench_line(books_line_put *line, int32_t booked_day, int64_t amount_cents, uint32_t ref_seed);
void bench_texts(books_line_put *line, const char *name, const char *reference, const char *party_account);

void bench_account_record(const books_set_account *request, bench_record *record);
void bench_statement_record(const books_submit_statement *request, bench_record *record);
void bench_batch_record(const bench_batch *batch, bench_record *record);

__attribute__((warn_unused_result)) uint8_t bench_put_account(const books_set_account *request);
__attribute__((warn_unused_result)) uint8_t bench_put_statement(const books_submit_statement *request);
__attribute__((warn_unused_result)) uint8_t bench_put_line(uint16_t statement, const books_line_put *line);
__attribute__((warn_unused_result)) uint8_t bench_put_lines(uint16_t statement, const books_line_put *lines, uint8_t count);
__attribute__((warn_unused_result)) books_answered bankbook_bench_answered(void);
__attribute__((warn_unused_result)) books_answered_batch bench_batch_answer(void);
__attribute__((warn_unused_result)) books_line_result bankbook_bench_result(uint32_t index);
__attribute__((warn_unused_result)) books_bankbook_rejected bankbook_bench_rejected(void);
__attribute__((warn_unused_result)) books_bankbook_line_set bench_line_set(uint32_t index, bench_record *record);

__attribute__((warn_unused_result)) bool bankbook_bench_close_month(int32_t month_first);
__attribute__((warn_unused_result)) bool bench_reopen_month(int32_t month_first);
__attribute__((warn_unused_result)) uint8_t bench_void(uint8_t what, uint32_t target, uint8_t reason);
__attribute__((warn_unused_result)) bool bench_fold_text(uint32_t line, uint8_t field, const char *text);
__attribute__((warn_unused_result)) bool bench_fold_line(const books_bankbook_line_set *line, const char *texts);
__attribute__((warn_unused_result)) bool bench_october(void);

#endif
