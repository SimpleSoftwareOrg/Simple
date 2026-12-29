#include <string.h>

#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { FORM_WORD_BITS = 64, FORM_CLASS_BITS = 32 };

_Static_assert(SCREENBLOCK_CLASSES < FORM_CLASS_BITS, "every class has its bit");

const pageblocks_part *pageblocks_part_of(const pageblocks_block *block) {
    const pageblocks_part *part = block->bound != NULL ? block->bound->part : block->part;
    return part != NULL && part->drawn != NULL ? part : NULL;
}

uint32_t pageblocks_classes_shown(const pageblocks_bound *bound, uint32_t place) {
    const rows_table *table = pageblocks_table(bound, place);
    const uint64_t *columns = bound->sources[place].columns;
    uint32_t classes = 0;
    for (uint32_t index = 0; index < table->column_count && index < ROWS_BOUND_COLUMNS; index++) {
        bool shown = (columns[index / FORM_WORD_BITS] >> (index % FORM_WORD_BITS) & 1) == 1;
        if (shown && table->columns[index].kind != ROWS_COLUMN_LINK) classes |= UINT32_C(1) << table->columns[index].class;
    }
    return classes;
}

static bool form_ask(pageblocks *look, const pageblocks_block *block, pageblocks_formed *formed) {
    const pageblocks_asks *asks = &look->own.asks;
    bool side = block->beside || block->aside;
    pageblocks_form form = {.part = block->part, .key = block->key, .room = blockpage_room_column(&look->plan.page, side),
                            .classes_left_out = look->classes_left_out};
    core_buf_t out;
    if (asks->document == NULL || !core_buf_init(&out, formed->document, sizeof formed->document)) return false;
    if (!asks->document(asks->context, &look->own.ask, &form, &out)) return false;
    size_t bytes = core_buf_len(&out);
    core_buf_put_char(&out, '\0');
    return !core_buf_overflow(&out) && strlen(formed->document) == bytes;
}

static bool form_shows_only_open(const pageblocks *look, const pageblocks_bound *bound) {
    uint32_t classes = 0;
    for (uint32_t place = 0; place < pageblocks_shown(bound->part); place++) classes |= pageblocks_classes_shown(bound, place);
    return (classes & look->classes_left_out) == 0;
}

void pageblocks_form_block(pageblocks *look, uint32_t index) {
    pageblocks_block *block = &look->plan.blocks[index];
    pageblocks_formed *formed = &look->formed[index];
    if (block->bound != NULL || pageblocks_part_of(block) == NULL || !form_ask(look, block, formed)) return;
    formed->drawn = *block->part->drawn;
    formed->drawn.document = formed->document;
    formed->part = *block->part;
    formed->part.drawn = &formed->drawn;
    if (!pageblocks_bind(&formed->bound, &formed->part, look->own.asks.rules->documents, &look->arena)) return;
    if (form_shows_only_open(look, &formed->bound)) block->bound = &formed->bound;
}
