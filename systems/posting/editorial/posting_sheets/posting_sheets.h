#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_POSTING_SHEETS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_POSTING_SHEETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

enum { POSTING_SHEETS_TITLE_BYTES = 90 };

enum {
    POSTING_SHEETS_SHAPE_WAITING = 1,
    POSTING_SHEETS_SHAPE_POST = 2,
    POSTING_SHEETS_SHAPE_PICTURE = 3,
    POSTING_SHEETS_SHAPE_PLACE = 4,
    POSTING_SHEETS_SHAPE_NOTE = 5,
    POSTING_SHEETS_SHAPE_UNREAD = 6,
    POSTING_SHEETS_SHAPE_PLANNED = 7,
    POSTING_SHEETS_SHAPE_NOT_SENT = 8,
    POSTING_SHEETS_SHAPE_FACT = 9,
    POSTING_SHEETS_SHAPE_TIME = 10,
    POSTING_SHEETS_SHAPE_ABOUT = 11,
    POSTING_SHEETS_SHAPE_MORE = 12,
    POSTING_SHEETS_SHAPE_WARNING = 13,
    POSTING_SHEETS_SHAPE_STATE_BAD = 14,
    POSTING_SHEETS_SHAPE_STATE_ASKS = 15,
    POSTING_SHEETS_SHAPE_STATE_CALM = 16,
    POSTING_SHEETS_SHAPE_CHANNEL = 17
};

typedef bool (*posting_sheets_refused_fn)(const void *context, const uint8_t number[EDITORIAL_ID_BYTES]);

typedef struct posting_sheets_viewer {
    const posting_ask_access *access;
    const void *context;
    const drafting_state *names;
    posting_sheets_refused_fn is_refused;
    goes_out_facts goes;
    uint32_t person;
    int32_t base_offset_s;
    bool only_looks;
    uint8_t reserved[7];
} posting_sheets_viewer;

typedef struct posting_sheets_page {
    const posting_sheets_viewer *viewer;
    unsigned char *place;
    uint32_t capacity;
    uint32_t bytes;
    uint32_t before;
    bool gone;
    bool whole;
    uint8_t reserved[2];
} posting_sheets_page;

typedef struct posting_sheets_books {
    const posts_state *posts;
    const posting_content_state *content;
} posting_sheets_books;

extern const rows_table posting_sheets_waiting_table;
extern const rows_table posting_sheets_planned_table;
extern const rows_table posting_sheets_not_sent_table;
extern const rows_table posting_sheets_post_table;

void posting_sheets_fill_waiting(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer);
void posting_sheets_fill_planned(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer);
void posting_sheets_fill_not_sent(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer);
void posting_sheets_fill_post(rows *builder, const posting_page_show_source *source, const posting_sheets_viewer *viewer);
core_str_t posting_sheets_title_of(const posting_sheets_books *books, core_str_t number, char room[POSTING_SHEETS_TITLE_BYTES]);
void posting_sheets_begin_page(posting_sheets_page *page);
void posting_sheets_collect_waiting(const posting_page_wait_source *source, const void *user);
void posting_sheets_collect_planned(const posting_page_wait_source *source, const void *user);
void posting_sheets_collect_not_sent(const posting_page_wait_source *source, const void *user);
void posting_sheets_collect_post(const posting_page_show_source *source, const void *user);
bool posting_sheets_is_left_post(const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_sheets_viewer *viewer);
uint8_t posting_sheets_state_of_call(const posting_content_pub *pub, bool is_online);
uint8_t posting_sheets_state_of_pub(const posting_content_state *content, const posting_content_pub *pub,
                                    uint8_t out, const posting_sheets_viewer *viewer);

#endif
