#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_FUZZ_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_FUZZ_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/monthend/tests/monthend_model.h"

enum { FUZZ_SEED_BYTES = 16, FUZZ_STORED_MAX = 12, FUZZ_REQUESTS_MAX = 6, FUZZ_POOL_MONTHS = 14 };

enum {
    FUZZ_BODY_A = sizeof(books_monthend_marked) > sizeof(books_monthend_closed) ? sizeof(books_monthend_marked) : sizeof(books_monthend_closed),
    FUZZ_BODY_B = FUZZ_BODY_A > sizeof(books_monthend_reopened) ? FUZZ_BODY_A : sizeof(books_monthend_reopened),
    FUZZ_BODY_C = FUZZ_BODY_B > sizeof(books_monthend_class_set) ? FUZZ_BODY_B : sizeof(books_monthend_class_set),
    FUZZ_BODY_D = FUZZ_BODY_C > sizeof(books_monthend_rejected) ? FUZZ_BODY_C : sizeof(books_monthend_rejected),
    FUZZ_BODY_E = FUZZ_BODY_D > sizeof(books_monthend_confirm) ? FUZZ_BODY_D : sizeof(books_monthend_confirm),
    FUZZ_BODY_F = FUZZ_BODY_E > sizeof(books_monthend_set_supplier_class) ? FUZZ_BODY_E : sizeof(books_monthend_set_supplier_class),
    FUZZ_BODY_BYTES = FUZZ_BODY_F > sizeof(books_monthend_reopen) ? FUZZ_BODY_F : sizeof(books_monthend_reopen)
};

typedef struct fuzz_record {
    uint16_t kind;
    uint32_t length;
    int64_t time_us;
    bool close_check;
    _Alignas(8) unsigned char body[FUZZ_BODY_BYTES];
} fuzz_record;

void monthend_fuzz_require(bool holds);
void fuzz_pools(void);
__attribute__((warn_unused_result)) int32_t fuzz_pool_month(uint32_t index);
void monthend_fuzz_read_stored(const uint8_t *seed, fuzz_record *record);
void fuzz_read_request(const uint8_t *seed, fuzz_record *record);
void monthend_fuzz_preset(uint8_t flags, monthend_months *state);

#endif
