#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_TESTS_ICASH_LINES_FUZZ_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_LINES_TESTS_ICASH_LINES_FUZZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/icash/icash_lines/icash_lines.h"

enum { FUZZ_LINES_MOST = 134, FUZZ_BODY_ROOM = 65536 };

typedef struct fuzz_source {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_source;

typedef struct fuzz_expected {
    icash_lines_rc result;
    icash_lines_receipt receipt;
} fuzz_expected;

typedef struct fuzz_doc {
    unsigned char body[FUZZ_BODY_ROOM];
    uint32_t bytes;
} fuzz_doc;

typedef struct fuzz_decimal {
    bool negative;
    uint64_t whole;
    uint32_t fraction;
    uint8_t places;
} fuzz_decimal;

void icash_lines_fuzz_require(bool holds);
__attribute__((warn_unused_result)) uint8_t icash_lines_fuzz_byte(fuzz_source *source);
__attribute__((warn_unused_result)) uint8_t fuzz_below(fuzz_source *source, uint8_t bound);
__attribute__((warn_unused_result)) bool fuzz_to_i32(int64_t value, int32_t *out);
void fuzz_put(fuzz_doc *doc, const char *text);
void fuzz_put_decimal(fuzz_doc *doc, const fuzz_decimal *decimal, bool quoted);
void fuzz_put_number(fuzz_doc *doc, uint64_t value);
__attribute__((warn_unused_result)) int64_t fuzz_model_round(const fuzz_decimal *decimal, uint32_t scale_places);
__attribute__((warn_unused_result)) bool fuzz_model_line_cents(const fuzz_decimal *quantity, const fuzz_decimal *price, int64_t *cents);
void fuzz_generate(fuzz_source *source, fuzz_doc *doc, fuzz_expected *expected);

#endif
