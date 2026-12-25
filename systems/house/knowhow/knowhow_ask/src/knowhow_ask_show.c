#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_ask/src/knowhow_ask_glue.h"

static void put_head(rows *builder, const knowhow_ask_shown *shown) {
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Article ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->article->article);
    rows_literal(builder, ": ");
    knowhow_ask_put_plain(builder, shown->parts.parts[KNOWHOW_PART_TITLE]);
    rows_literal(builder, "\nVersion ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->version->number);
    rows_literal(builder, " of ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->article->latest);
    rows_literal(builder, ", ");
    knowhow_columns_put_time(builder, KNOWHOW_ASK_KEY_TEXT, shown->version->time_us);
    rows_literal(builder, " by ");
    knowhow_ask_put_name(builder, shown->facts->roles, shown->version->editor);
    rows_literal(builder, "; category ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->article->category);
    rows_literal(builder, "; ");
    knowhow_ask_put_access(builder, shown->article->access);
    rows_literal(builder, (shown->version->flags & KNOWHOW_FLAG_RESTORED) != 0u ? "; restores an earlier version\n" : "\n");
}

static void put_tags(rows *builder, core_str_t tags) {
    if (tags.len == 0u) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Tags: ");
    knowhow_ask_put_plain(builder, tags);
    rows_literal(builder, "\n");
}

static void put_steps(rows *builder, core_str_t steps) {
    uint32_t number = 1;
    size_t start = 0;
    if (steps.len == 0u) return;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "Steps:\n");
    for (size_t place = 0; place <= steps.len; place++) {
        if (place < steps.len && steps.ptr[place] != '\n') continue;
        rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, number);
        number++;
        rows_literal(builder, ". ");
        knowhow_ask_put_plain(builder, (core_str_t){steps.ptr + start, place - start});
        rows_literal(builder, "\n");
        start = place + 1u;
    }
}

static void put_more(rows *builder, const knowhow_ask_shown *shown, uint32_t next) {
    rows_literal(builder, "\n\nMore: the body has ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->parts.parts[KNOWHOW_PART_BODY].len);
    rows_literal(builder, " bytes; ask get_knowhow_article with article ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->article->article);
    rows_literal(builder, ", version ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, shown->version->number);
    rows_literal(builder, " and offset ");
    rows_unsigned(builder, KNOWHOW_ASK_KEY_NUMBER, next);
    rows_literal(builder, ".");
}

static uint32_t start_of(core_str_t body, uint32_t offset) {
    const unsigned char *bytes = (const unsigned char *)body.ptr;
    uint32_t start = offset;
    while (start < body.len && (bytes[start] & 0xC0u) == 0x80u) start++;
    return start;
}

static void put_body(rows *builder, const knowhow_ask_shown *shown) {
    core_str_t body = shown->parts.parts[KNOWHOW_PART_BODY];
    uint32_t length = body.len & UINT32_MAX;
    uint32_t start = start_of(body, shown->offset);
    uint32_t room = KNOWHOW_ASK_PAGE_BYTES - KNOWHOW_ASK_PAGE_SLACK;
    uint32_t end = length;
    if (start >= length) return;
    room = rows_shown(builder) < room ? room - rows_shown(builder) : 1u;
    if (length - start > room) end = knowhow_columns_boundary(body, start + room);
    if (end <= start) end = length;
    rows_begin(builder, KNOWHOW_ASK_SHAPE_LINE);
    rows_literal(builder, "\n");
    rows_text(builder, KNOWHOW_ASK_KEY_TEXT, (core_str_t){body.ptr + start, end - start});
    if (end < length) put_more(builder, shown, end);
    rows_literal(builder, "\n");
}

void knowhow_ask_fill_article(rows *builder, const void *subject) {
    const knowhow_ask_shown *shown = subject;
    put_head(builder, shown);
    if (shown->offset == 0u) {
        knowhow_ask_put_about(builder, shown);
        put_tags(builder, shown->parts.parts[KNOWHOW_PART_TAGS]);
        put_steps(builder, shown->parts.parts[KNOWHOW_PART_STEPS]);
    }
    put_body(builder, shown);
}
