#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SRC_POSTING_PAGE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SRC_POSTING_PAGE_INTERNAL_H

#include "systems/posting/editorial/posting_page/posting_page.h"

typedef enum posting_page_fact {
    POSTING_PAGE_FACT_POST = 1,
    POSTING_PAGE_FACT_EVENT = 2,
    POSTING_PAGE_FACT_CHANNEL = 3,
    POSTING_PAGE_FACT_LANG = 4,
    POSTING_PAGE_FACT_REVISION = 5,
    POSTING_PAGE_FACT_TITLE = 6,
    POSTING_PAGE_FACT_DATE = 7,
    POSTING_PAGE_FACT_STARTS = 8,
    POSTING_PAGE_FACT_ENDS = 9,
    POSTING_PAGE_FACT_CHANNEL_NAME = 10,
    POSTING_PAGE_FACT_TEXT_BLOB = 11,
    POSTING_PAGE_FACT_IMAGES = 12,
    POSTING_PAGE_FACT_IMAGE = 13,
    POSTING_PAGE_FACT_PUB = 14,
    POSTING_PAGE_FACT_MORE_PUBS = 15
} posting_page_fact;

extern const char posting_page_missing_event_text[];

void posting_page_put_ids(const posting_page_wait_row *input, posting_columns_item *item);
void posting_page_put_night(const posting_page_wait_row *input, posting_columns_item *item);
void posting_page_put_leaves(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                             posting_page_room *room, posting_columns_item *item);
void posting_page_put_picture(const posting_page_wait_row *input, posting_page_room *room,
                              posting_columns_item *item);
void posting_page_put_lang(const posting_page_wait_row *input, posting_page_room *room,
                           posting_columns_item *item);
void posting_page_put_shared_item(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                                  posting_page_room *room, posting_columns_item *item);
void posting_page_fill_pictures_and_places(rows *builder, const posting_page_show_source *src);
void posting_page_build_show_pics(const posting_page_show_input *input, posting_page_show_room *room,
                                  posting_columns_picture *pics, uint32_t *count);
void posting_page_build_show_places(const posting_page_show_input *input, const posting_view_buf *sheet,
                                    posting_page_show_room *room);
bool posting_page_pub_parse_head(core_str_t line, uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t *revision);
bool posting_page_said_check_part(const posting_columns_show *show, uint8_t target, core_str_t body);
bool posting_page_said_check_fact(const posting_page_said_context *ctx, uint8_t fact,
                                  core_str_t line, core_str_t body);
char posting_page_upper_ascii(char letter);
size_t posting_page_line_end(const posting_view_buf *sheet, size_t start);
bool posting_page_eq_cstr(core_str_t text, const char *word);
bool posting_page_said_starts(core_str_t text, const char *prefix);
core_str_t posting_page_find_line(const posting_view_buf *sheet, const char *prefix);
void posting_page_fill_show_no_work(rows *builder, const posting_page_show_source *src);
uint32_t posting_page_measure_show(const posting_columns_show *show);

#endif
