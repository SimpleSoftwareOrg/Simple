#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_words/cases_words.h"

enum { FULL_PARTS = 5, FULL_SHARE = 4 };

bool cases_words_nearly_full(uint32_t used, uint32_t most) {
    return (uint64_t)used * FULL_PARTS >= (uint64_t)most * FULL_SHARE;
}

void cases_words_put_table(rows *builder, const cases_words_table *table) {
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, table->label);
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, table->used);
    rows_literal(builder, " of ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, table->most);
    rows_literal(builder, ".\n");
    if (!cases_words_nearly_full(table->used, table->most)) return;
    rows_literal(builder, "Warning: ");
    rows_literal(builder, table->full);
    rows_literal(builder, " are 80% full or more; when full, new ones are refused and the old ones stay.\n");
}
