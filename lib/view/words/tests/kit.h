#ifndef LIB_VIEW_WORDS_TESTS_KIT_H
#define LIB_VIEW_WORDS_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/words/words.h"

enum { KIT_KEY = 9, KIT_BASE_OFFSET_S = 7200, KIT_INPUTS_MAX = 262144 };

typedef struct kit_input {
    int64_t number;
    uint64_t count;
    uint16_t currency;
    uint8_t identity[WORDS_IDENTITY_BYTES];
} kit_input;

typedef void (*kit_writer)(rows *builder, const kit_input *input);

extern const int64_t kit_last_noon_utc;
extern const int64_t kit_last_day_utc;
extern const int64_t kit_last_local_utc;
extern const int64_t kit_last_utc;

__attribute__((warn_unused_result)) rows *words_kit_begin(void);
__attribute__((warn_unused_result)) const char *words_kit_end(void);
__attribute__((warn_unused_result)) size_t kit_cells_bytes(void);
__attribute__((warn_unused_result)) const unsigned char *kit_cells(void);

__attribute__((warn_unused_result)) bool words_kit_same(kit_writer model, kit_writer library, const kit_input *input);
__attribute__((warn_unused_result)) uint64_t words_kit_next(uint64_t *state);
__attribute__((warn_unused_result)) const int64_t *kit_days(size_t *count);
__attribute__((warn_unused_result)) const int64_t *kit_instants(size_t *count);
__attribute__((warn_unused_result)) const int64_t *kit_amounts(size_t *count);
__attribute__((warn_unused_result)) size_t kit_differ(kit_writer model, kit_writer library, const int64_t *numbers, size_t count);

#endif
