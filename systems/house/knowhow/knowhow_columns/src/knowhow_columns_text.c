#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/knowhow/knowhow_columns/src/knowhow_columns_internal.h"

void knowhow_columns_put_name(rows *builder, core_str_t name, uint32_t person) {
    if (builder == NULL) return;
    if (name.len > 0u) {
        rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, name, ROWS_MASK_SPACE);
        return;
    }
    rows_literal(builder, "person ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, person);
}

static void knowhow_columns_put_version_line(rows *builder, const knowhow_columns_head *head) {
    rows_literal(builder, "\nVersion ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, head->version);
    rows_literal(builder, " of ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, head->latest);
    rows_literal(builder, ", ");
    knowhow_columns_put_time(builder, KNOWHOW_COLUMNS_TEXT_KEY, head->time_us);
    rows_literal(builder, " by ");
    knowhow_columns_put_name(builder, head->editor_name, head->editor);
    rows_literal(builder, "; category ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, head->category);
    rows_literal(builder, "; ");
    rows_literal(builder, head->owners_only != 0u ? "owners only" : "staff");
    rows_literal(builder, head->restored != 0u ? "; restores an earlier version\n" : "\n");
}

void knowhow_columns_put_head_line(rows *builder, const knowhow_columns_head *head) {
    if (builder == NULL || head == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "Article ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, head->article);
    rows_literal(builder, ": ");
    rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, head->title, ROWS_MASK_SPACE);
    knowhow_columns_put_version_line(builder, head);
}

void knowhow_columns_put_tags_line(rows *builder, core_str_t tags) {
    if (builder == NULL || tags.len == 0u) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "Tags: ");
    rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, tags, ROWS_MASK_SPACE);
    rows_literal(builder, "\n");
}

static void knowhow_columns_put_step_line(rows *builder, core_str_t line, uint32_t *number, bool *skip_number) {
    if (*skip_number) {
        *skip_number = false;
    } else {
        rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, *number);
        rows_literal(builder, ". ");
    }
    (*number)++;
    rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, line, ROWS_MASK_SPACE);
    rows_literal(builder, "\n");
}

void knowhow_columns_put_steps_from(rows *builder, const knowhow_columns_steps_at *at_step) {
    uint32_t number = 0;
    size_t start = 0;
    bool skip_number = false;
    if (builder == NULL || at_step == NULL || at_step->steps.len == 0u) return;
    if (at_step->start >= at_step->steps.len) return;
    number = at_step->number;
    start = at_step->start;
    skip_number = at_step->continued != 0u;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "Steps:\n");
    for (size_t place = start; place <= at_step->steps.len; place++) {
        if (place < at_step->steps.len && at_step->steps.ptr[place] != '\n') continue;
        knowhow_columns_put_step_line(builder, (core_str_t){at_step->steps.ptr + start, place - start}, &number, &skip_number);
        start = place + 1u;
    }
}

void knowhow_columns_put_steps(rows *builder, core_str_t steps) {
    knowhow_columns_steps_at at_step = {.steps = steps, .start = 0, .number = 1, .continued = 0};
    knowhow_columns_put_steps_from(builder, &at_step);
}

uint32_t knowhow_columns_letter_start(core_str_t body, uint32_t offset) {
    const unsigned char *bytes = (const unsigned char *)body.ptr;
    uint32_t start = offset;
    if (body.ptr == NULL) return 0;
    while (start < body.len && json_utf8_continues(bytes[start])) start++;
    return start;
}

static void knowhow_columns_put_more(rows *builder, const knowhow_columns_body_page *page, uint32_t next) {
    rows_literal(builder, "\n\nMore: the body has ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, page->body.len);
    rows_literal(builder, " bytes; ask get_knowhow_article with article ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, page->article);
    rows_literal(builder, ", version ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, page->version);
    rows_literal(builder, " and offset ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, next);
    rows_literal(builder, ".");
}

static uint32_t knowhow_columns_body_end(const rows *builder, const knowhow_columns_body_page *page, uint32_t start,
                                         uint32_t length) {
    uint32_t room = rows_shown(builder) < page->room ? page->room - rows_shown(builder) : 1u;
    uint32_t end = length;
    if (length - start > room) end = knowhow_columns_boundary(page->body, start + room);
    return end <= start ? length : end;
}

void knowhow_columns_put_body_page(rows *builder, const knowhow_columns_body_page *page) {
    uint32_t length = 0;
    uint32_t start = 0;
    uint32_t end = 0;
    if (builder == NULL || page == NULL || page->body.ptr == NULL) return;
    if (!core_narrow_u32(page->body.len, &length)) return;
    start = knowhow_columns_letter_start(page->body, page->offset);
    if (start >= length) return;
    end = knowhow_columns_body_end(builder, page, start, length);
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "\n");
    rows_text(builder, KNOWHOW_COLUMNS_TEXT_KEY, (core_str_t){page->body.ptr + start, end - start});
    if (end < length) knowhow_columns_put_more(builder, page, end);
    rows_literal(builder, "\n");
}

void knowhow_columns_put_checked(rows *builder, const knowhow_columns_checked *checked) {
    bool stale = false;
    if (builder == NULL || checked == NULL) return;
    stale = knowhow_columns_stale(checked->checked_day, checked->created_us, checked->today);
    if (checked->checked_day == 0 && !stale) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    if (checked->checked_day == 0) {
        rows_literal(builder, "Never checked");
    } else {
        rows_literal(builder, "Checked ");
        knowhow_columns_put_day(builder, KNOWHOW_COLUMNS_TEXT_KEY, checked->checked_day);
        rows_literal(builder, " by ");
        knowhow_columns_put_name(builder, checked->checker_name, checked->checker);
        rows_literal(builder, " at version ");
        rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, checked->checked_version);
    }
    rows_literal(builder, stale ? "; stale: not checked for 180 days or more.\n" : ".\n");
}

void knowhow_columns_put_own_read(rows *builder, bool read, bool asked, uint32_t version) {
    if (builder == NULL || (!read && !asked)) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, read ? "You marked version " : "You have not marked version ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, version);
    rows_literal(builder, read ? " read.\n" : " read; mark_knowhow_read records it.\n");
}

void knowhow_columns_put_snippet_line(rows *builder, core_str_t slice, core_str_t needle) {
    uint32_t start = 0;
    uint32_t end = 0;
    if (builder == NULL || !knowhow_columns_span(slice, needle, &start, &end)) return;
    rows_literal(builder, "   ");
    if (start > 0u) rows_literal(builder, "...");
    rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, (core_str_t){slice.ptr + start, end - start}, ROWS_MASK_SPACE);
    if (end < slice.len) rows_literal(builder, "...");
    rows_literal(builder, "\n");
}

void knowhow_columns_put_search_head(rows *builder, core_str_t needle, uint32_t count) {
    if (builder == NULL) return;
    rows_begin(builder, KNOWHOW_COLUMNS_SHAPE_LINE);
    rows_literal(builder, "Articles with \"");
    rows_text_masked(builder, KNOWHOW_COLUMNS_TEXT_KEY, needle, ROWS_MASK_SPACE);
    rows_literal(builder, "\": ");
    rows_unsigned(builder, KNOWHOW_COLUMNS_NUMBER_KEY, count);
    rows_literal(builder, " (title hits first, then the most hits)\n");
}
