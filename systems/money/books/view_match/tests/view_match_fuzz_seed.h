#ifndef SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_MATCH_TESTS_VIEW_MATCH_FUZZ_SEED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FUZZ_LINES = 6, FUZZ_ENTRIES = 3, FUZZ_INVOICES = 3, FUZZ_REQUESTS = 2, FUZZ_MATCHES = 5, FUZZ_FLOOD = 260 };

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

__attribute__((warn_unused_result)) fuzz_cursor match_fuzz_start(const uint8_t *data, size_t size);
__attribute__((warn_unused_result)) uint8_t match_fuzz_byte(fuzz_cursor *source);
__attribute__((warn_unused_result)) uint32_t match_fuzz_pick(fuzz_cursor *source, size_t count);
__attribute__((warn_unused_result)) uint32_t match_fuzz_word(fuzz_cursor *source);
__attribute__((warn_unused_result)) int64_t fuzz_wide(fuzz_cursor *source);
__attribute__((warn_unused_result)) bool match_fuzz_seed_world(fuzz_cursor *source);

#endif
