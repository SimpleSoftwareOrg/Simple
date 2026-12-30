#ifndef SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_FUZZ_SEED_H
#define SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_FUZZ_SEED_H

#include <stddef.h>
#include <stdint.h>

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t index;
    uint64_t state;
} fuzz_cursor;

__attribute__((warn_unused_result)) fuzz_cursor view_pnl_fuzz_start(const uint8_t *data, size_t size);
__attribute__((warn_unused_result)) uint8_t view_pnl_fuzz_byte(fuzz_cursor *source);
__attribute__((warn_unused_result)) uint32_t view_pnl_fuzz_pick(fuzz_cursor *source, size_t count);
__attribute__((warn_unused_result)) uint32_t view_pnl_fuzz_word(fuzz_cursor *source);
__attribute__((warn_unused_result)) int64_t view_pnl_fuzz_wide(fuzz_cursor *source);
__attribute__((warn_unused_result)) int64_t view_pnl_fuzz_modest(fuzz_cursor *source);
void view_pnl_fuzz_seed_world(fuzz_cursor *source);
__attribute__((warn_unused_result)) const char *view_pnl_fuzz_month(fuzz_cursor *source);
__attribute__((warn_unused_result)) const char *fuzz_eik(fuzz_cursor *source);

#endif
