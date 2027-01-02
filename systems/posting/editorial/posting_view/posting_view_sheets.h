#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_SHEETS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_SHEETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_sheets/posting_sheets.h"
#include "systems/posting/editorial/posting_view/posting_view.h"
#include "systems/posting/editorial/yes_sheet/yes_sheet.h"

typedef struct posting_view_sheet_ask {
    const posting_view_facts *facts;
    posting_view_scratch *scratch;
    core_str_t item;
    uint32_t rows;
    uint8_t list;
    uint8_t reserved[3];
} posting_view_sheet_ask;

__attribute__((warn_unused_result)) bool posting_view_collect_list(const posting_view_sheet_ask *ask, posting_sheets_page *page);
__attribute__((warn_unused_result)) bool posting_view_collect_post(const posting_view_sheet_ask *ask, posting_sheets_page *page);

#endif
