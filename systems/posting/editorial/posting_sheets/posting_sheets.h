#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_POSTING_SHEETS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_SHEETS_POSTING_SHEETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_page/posting_page.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/posting/editorial/posting_shapes/posting_shapes.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/text_look/text_look.h"

enum { POSTING_SHEETS_TITLE_BYTES = 90 };

typedef bool (*posting_sheets_refused_fn)(const void *context, const uint8_t number[EDITORIAL_ID_BYTES]);

typedef struct posting_sheets_viewer {
    const posting_ask_access *access;
    const void *context;
    const drafting_state *names;
    const posts_state *posts;
    posting_sheets_refused_fn is_refused;
    goes_out_facts goes;
    uint32_t person;
    int32_t base_offset_s;
    bool only_looks;
    uint8_t reserved[7];
} posting_sheets_viewer;

typedef struct posting_sheets_page {
    const posting_sheets_viewer *viewer;
    text_look_out *look_room;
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

typedef enum posting_sheets_kind { POSTING_SHEETS_WAITING = 0, POSTING_SHEETS_PLANNED = 1, POSTING_SHEETS_NOT_SENT = 2 } posting_sheets_kind;

void posting_sheets_fill_list(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer, posting_sheets_kind kind);
void posting_sheets_fill_whole(rows *builder, const posting_page_show_source *source, const posting_sheets_viewer *viewer, text_look_out *look_room);
void posting_sheets_fill_waiting(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer);
void posting_sheets_fill_planned(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer);
void posting_sheets_fill_not_sent(rows *builder, const posting_page_wait_source *source, const posting_sheets_viewer *viewer);
void posting_sheets_fill_post(rows *builder, const posting_page_show_source *source, const posting_sheets_viewer *viewer,
                              text_look_out *look_room);
__attribute__((warn_unused_result)) core_str_t posting_sheets_title_of(const posting_sheets_books *books, core_str_t number,
                                                                       char room[POSTING_SHEETS_TITLE_BYTES]);
void posting_sheets_begin_page(posting_sheets_page *page);
void posting_sheets_collect_waiting(const posting_page_wait_source *source, const void *user);
void posting_sheets_collect_planned(const posting_page_wait_source *source, const void *user);
void posting_sheets_collect_not_sent(const posting_page_wait_source *source, const void *user);
void posting_sheets_collect_post(const posting_page_show_source *source, const void *user);
__attribute__((warn_unused_result)) bool posting_sheets_is_left_post(const uint8_t post_id[EDITORIAL_ID_BYTES], const posting_sheets_viewer *viewer);
__attribute__((warn_unused_result)) uint8_t posting_sheets_state_of_call(const posting_content_pub *pub, bool is_online);
__attribute__((warn_unused_result)) uint8_t posting_sheets_state_of_pub(const posting_content_state *content, const posting_content_pub *pub, uint8_t out,
                                                                        const posting_sheets_viewer *viewer);

#endif
