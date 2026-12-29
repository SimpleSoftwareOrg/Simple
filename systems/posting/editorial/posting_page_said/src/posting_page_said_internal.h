#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SAID_SRC_POSTING_PAGE_SAID_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_PAGE_SAID_SRC_POSTING_PAGE_SAID_INTERNAL_H

#include "systems/posting/editorial/posting_page_said/posting_page_said.h"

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

__attribute__((warn_unused_result)) bool posting_page_pub_parse_head(core_str_t line, uint8_t pub_id[EDITORIAL_ID_BYTES], uint32_t *revision);
__attribute__((warn_unused_result)) bool posting_page_said_check_part(const posting_columns_show *show, uint8_t target, core_str_t body);
__attribute__((warn_unused_result)) bool posting_page_said_check_fact(const posting_page_said_context *ctx, uint8_t fact,
                                                                      core_str_t line, core_str_t body);
__attribute__((warn_unused_result)) size_t posting_page_line_end(const posting_view_buf *sheet, size_t start);
__attribute__((warn_unused_result)) bool posting_page_eq_cstr(core_str_t text, const char *word);

#endif
