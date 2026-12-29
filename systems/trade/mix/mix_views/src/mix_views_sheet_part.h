#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_SRC_MIX_VIEWS_SHEET_PART_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_SRC_MIX_VIEWS_SHEET_PART_H

#include "systems/trade/mix/mix_views/mix_views_sheets.h"

enum {
    MIX_VIEWS_SHEET_NIGHT = 1,
    MIX_VIEWS_SHEET_LINE = 2,
    MIX_VIEWS_SHEET_NOTE = 3,
    MIX_VIEWS_SHEET_TOTAL = 4,
    MIX_VIEWS_SHEET_BEST = 5,
    MIX_VIEWS_SHEET_SELLER = 6
};

enum {
    MIX_VIEWS_SHEET_KEY_ID = 1,
    MIX_VIEWS_SHEET_KEY_NAME = 2,
    MIX_VIEWS_SHEET_KEY_COUNT_WORDS = 3,
    MIX_VIEWS_SHEET_KEY_AMOUNT = 4,
    MIX_VIEWS_SHEET_KEY_TEXT = 5,
    MIX_VIEWS_SHEET_KEY_DAY = 6
};

void mix_views_sheet_scan(const mix_views_bar_read *read);
__attribute__((warn_unused_result)) int64_t mix_views_sheet_less(int64_t first, int64_t second);
__attribute__((warn_unused_result)) int64_t mix_views_sheet_more(int64_t first, int64_t second);

#endif
