#include <string.h>

#include "systems/posting/editorial/posting_sheets/posting_sheets.h"

static void fill_waiting_page(rows *builder, const void *subject) {
    posting_sheets_fill_waiting(builder, subject);
}

static void fill_planned_page(rows *builder, const void *subject) {
    posting_sheets_fill_planned(builder, subject);
}

static void fill_not_sent_page(rows *builder, const void *subject) {
    posting_sheets_fill_not_sent(builder, subject);
}

static void fill_post_page(rows *builder, const void *subject) {
    posting_sheets_fill_post(builder, subject);
}

static uint32_t rows_above(size_t offset) {
    uint32_t above = 0u;
    if (offset > UINT32_MAX) return UINT32_MAX;
    memcpy(&above, &offset, sizeof above);
    return above;
}

static void collect_page(posting_sheets_page *page, rows_fill_fn fill, const void *source) {
    const rows_reply reply = {.fill = fill, .subject = source};
    page->whole = rows_collect(&reply, page->place, page->capacity, &page->bytes);
}

void posting_sheets_begin_page(posting_sheets_page *page) {
    page->bytes = 0u;
    page->before = 0u;
    page->gone = false;
    page->whole = false;
}

static void collect_list_page(posting_sheets_page *page, rows_fill_fn fill, const posting_page_wait_source *source) {
    page->before = rows_above(source->offset);
    collect_page(page, fill, source);
}

void posting_sheets_collect_waiting(const posting_page_wait_source *source, const void *user) {
    posting_sheets_page *const *page = user;
    collect_list_page(*page, fill_waiting_page, source);
}

void posting_sheets_collect_planned(const posting_page_wait_source *source, const void *user) {
    posting_sheets_page *const *page = user;
    collect_list_page(*page, fill_planned_page, source);
}

void posting_sheets_collect_not_sent(const posting_page_wait_source *source, const void *user) {
    posting_sheets_page *const *page = user;
    collect_list_page(*page, fill_not_sent_page, source);
}

void posting_sheets_collect_post(const posting_page_show_source *source, const void *user) {
    posting_sheets_page *const *page = user;
    collect_page(*page, fill_post_page, source);
}
