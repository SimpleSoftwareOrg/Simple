#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { PART_WORD_BITS = 64, PART_CLASS_BITS = 32 };

_Static_assert(SCREENBLOCK_CLASSES < PART_CLASS_BITS, "every class has its bit");

const pageblocks_part *pageblocks_part_of(const pageblocks_block *block) {
    const pageblocks_part *part = block->bound != NULL ? block->bound->part : NULL;
    return part != NULL && part->drawn != NULL ? part : NULL;
}

uint32_t pageblocks_classes_shown(const pageblocks_bound *bound, uint32_t place) {
    const rows_table *table = pageblocks_table(bound, place);
    const uint64_t *columns = bound->sources[place].columns;
    uint32_t classes = 0;
    for (uint32_t index = 0; index < table->column_count && index < ROWS_BOUND_COLUMNS; index++) {
        bool shown = (columns[index / PART_WORD_BITS] >> (index % PART_WORD_BITS) & 1) == 1;
        if (shown && table->columns[index].kind != ROWS_COLUMN_LINK) classes |= UINT32_C(1) << table->columns[index].class;
    }
    return classes;
}
