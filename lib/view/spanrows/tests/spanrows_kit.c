#include "lib/view/spanrows/tests/spanrows_kit.h"

#include <stdlib.h>
#include <string.h>

spanrows_room spanrows_kit_room;
spanrows spanrows_kit_rows;

static spanrows_span kit_spans[SPANROWS_SPANS_MAX + 1];
static uint32_t kit_count;
static char kit_text[SPANROWS_KIT_TEXT];

static void kit_require(bool holds) {
    if (!holds) abort();
}

void spanrows_kit_clear(void) {
    kit_count = 0;
}

spanrows_span *spanrows_kit_add(uint64_t key, uint64_t cause, uint64_t start_us, uint64_t end_us) {
    kit_require(kit_count <= SPANROWS_SPANS_MAX);
    spanrows_span *span = &kit_spans[kit_count];
    *span = (spanrows_span){.key = key, .cause = cause, .start_us = start_us, .end_us = end_us, .result = SPANROWS_GOOD};
    span->name = core_str_from_cstr("step");
    kit_count++;
    return span;
}

spanrows_answer spanrows_kit_look(uint64_t now_us) {
    spanrows_spans spans = {.spans = kit_spans, .now_us = now_us, .count = kit_count};
    memset(&spanrows_kit_room, SPANROWS_KIT_FILL, sizeof spanrows_kit_room);
    memset(&spanrows_kit_rows, SPANROWS_KIT_FILL, sizeof spanrows_kit_rows);
    return spanrows_look(&spans, &spanrows_kit_room, &spanrows_kit_rows);
}

static void kit_number(core_buf_t *text, uint64_t number, char after) {
    core_buf_put_u64(text, number);
    core_buf_put_char(text, after);
}

static void kit_put(core_buf_t *text, const spanrows_row *row) {
    kit_number(text, row->level, ' ');
    kit_number(text, row->key, ' ');
    kit_number(text, row->start, '-');
    kit_number(text, row->end, ' ');
    kit_number(text, row->sum_us, ' ');
    kit_number(text, row->marks, ' ');
    kit_number(text, row->spans, ' ');
    kit_require(spanrows_words(row, text));
}

const char *spanrows_kit_lines(uint32_t first, uint32_t count) {
    core_buf_t text;
    kit_require(core_buf_init(&text, kit_text, sizeof kit_text) && first + count <= SPANROWS_ROWS_MAX);
    for (uint32_t index = first; index < first + count; index++) {
        if (index > first) core_buf_put_char(&text, '\n');
        kit_put(&text, &spanrows_kit_rows.rows[index]);
    }
    return core_buf_cstr(&text);
}

const char *spanrows_kit_row(uint32_t index) {
    return spanrows_kit_lines(index, 1);
}
