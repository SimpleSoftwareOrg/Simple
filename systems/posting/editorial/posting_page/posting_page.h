#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_POSTING_PAGE_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_POSTING_PAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum {
    POSTING_PAGE_ROW_TEXT_BYTES = 2048,
    POSTING_PAGE_MOMENT_BYTES = 64,
    POSTING_PAGE_LANG_BYTES = 2,
    POSTING_PAGE_REST_BYTES = 23,
    POSTING_PAGE_SHAPE_LINE = 1,
    POSTING_PAGE_KEY_TEXT = 1
};

typedef struct posting_page_wait_row {
    const posting_content_state *content;
    const uint8_t *event_id;
    core_str_t title;
    core_str_t channel_name;
    core_str_t text;
    core_str_t image_names;
    posting_when_plan plan;
    posting_when_moment due_moment;
    int64_t event_start_utc;
    int32_t base_offset_s;
    uint32_t image_count;
    uint8_t item_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t has_post_id;
    uint8_t has_pub_id;
    uint8_t channel;
    uint8_t group;
    uint8_t can_approve;
    uint8_t reserved[1];
} posting_page_wait_row;

typedef struct posting_page_room {
    char *row_text;
    char *channel;
    char *beginning;
    char *moment;
    char *lang;
    posting_route_address *picture;
    posting_parts *parts;
    size_t row_text_cap;
    size_t channel_cap;
    size_t beginning_cap;
    size_t moment_cap;
} posting_page_room;

typedef void (*posting_page_gather_fn)(const void *ctx, const posting_order_key *item,
                                       posting_page_wait_row *row, posting_view_buf *text_buf);

typedef struct posting_page_wait_source {
    const void *ctx;
    const posting_order_key *chosen;
    posting_page_room *room;
    posting_page_gather_fn gather;
    uint32_t chosen_count;
    uint32_t reserved;
    size_t offset;
    size_t total;
} posting_page_wait_source;

void posting_page_build_wait(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                             posting_page_room *room, posting_columns_waiting *dest);
void posting_page_gather_and_build(const posting_page_wait_source *src, uint32_t index,
                                   posting_view_buf *text_buf, posting_columns_waiting *dest);
void posting_page_fill_wait(rows *builder, const void *subject);

void posting_page_fill_text_line(rows *builder, const void *subject);
void posting_page_put_held_back(posting_view_buf *buf, const approval_words_post *post);
bool posting_page_old_post_stays(const approval_words_post *post);
void posting_page_put_taken_down(posting_view_buf *buf, const approval_words_post *post);
bool posting_page_say_changed_setup(posting_view_buf *buf, const posting_content_state *content,
                                    const unsigned char *line, size_t len);
void posting_page_put_answer_words(posting_view_buf *buf, ev_bytes tail);

#endif
