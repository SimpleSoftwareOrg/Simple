#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_SRC_MIX_VIEWS_SHEET_PART_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_SRC_MIX_VIEWS_SHEET_PART_H

#include "systems/trade/mix/mix_views/mix_views_sheets.h"

enum { MIX_VIEWS_SHEET_NIGHT = 1, MIX_VIEWS_SHEET_GROUP, MIX_VIEWS_SHEET_PRODUCT };

enum {
    MIX_VIEWS_SHEET_KEY_ID = 1,
    MIX_VIEWS_SHEET_KEY_DAY,
    MIX_VIEWS_SHEET_KEY_FINAL,
    MIX_VIEWS_SHEET_KEY_SOLD,
    MIX_VIEWS_SHEET_KEY_BAR,
    MIX_VIEWS_SHEET_KEY_RECEIPTS,
    MIX_VIEWS_SHEET_KEY_DISCOUNT,
    MIX_VIEWS_SHEET_KEY_ABOVE,
    MIX_VIEWS_SHEET_KEY_OTHER_GROUPS,
    MIX_VIEWS_SHEET_KEY_OTHER_PRODUCTS,
    MIX_VIEWS_SHEET_KEY_OTHER_PRODUCTS_MILLI,
    MIX_VIEWS_SHEET_KEY_NAME,
    MIX_VIEWS_SHEET_KEY_INVENTORY,
    MIX_VIEWS_SHEET_KEY_CENTS,
    MIX_VIEWS_SHEET_KEY_MILLI
};

void mix_views_sheet_scan(const mix_views_bar_read *read);
__attribute__((warn_unused_result)) int64_t mix_views_sheet_less(int64_t first, int64_t second);
__attribute__((warn_unused_result)) int64_t mix_views_sheet_more(int64_t first, int64_t second);

#endif
