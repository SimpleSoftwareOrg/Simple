#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SRC_POSTING_PAGE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SRC_POSTING_PAGE_INTERNAL_H

#include "systems/posting/editorial/posting_page/posting_page.h"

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

#endif
