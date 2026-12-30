#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SRC_POSTING_PAGE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SRC_POSTING_PAGE_INTERNAL_H

#include "systems/posting/editorial/posting_page/posting_page.h"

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
void posting_page_fill_show_no_work(rows *builder, const posting_page_show_source *src);
__attribute__((warn_unused_result)) uint32_t posting_page_measure_show(const posting_columns_show *show);

#endif
