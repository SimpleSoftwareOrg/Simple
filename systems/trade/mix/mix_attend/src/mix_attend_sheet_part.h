#ifndef SYSTEMS_TRADE_MIX_MIX_ATTEND_SRC_MIX_ATTEND_SHEET_PART_H
#define SYSTEMS_TRADE_MIX_MIX_ATTEND_SRC_MIX_ATTEND_SHEET_PART_H

#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"

enum {
    MIX_ATTEND_SHEET_NIGHT = 1,
    MIX_ATTEND_SHEET_LINE = 2,
    MIX_ATTEND_SHEET_NOTE = 3,
    MIX_ATTEND_SHEET_TOTAL = 4,
    MIX_ATTEND_SHEET_COUNT = 5
};

enum {
    MIX_ATTEND_SHEET_KEY_ID = 1,
    MIX_ATTEND_SHEET_KEY_NAME = 2,
    MIX_ATTEND_SHEET_KEY_COUNT_WORDS = 3,
    MIX_ATTEND_SHEET_KEY_AMOUNT = 4,
    MIX_ATTEND_SHEET_KEY_TEXT = 5,
    MIX_ATTEND_SHEET_KEY_DAY = 6
};

void mix_attend_sheet_scan(const mix_attend_door_read *read);
__attribute__((warn_unused_result)) int64_t mix_attend_sheet_less(int64_t first, int64_t second);
__attribute__((warn_unused_result)) int64_t mix_attend_sheet_more(int64_t first, int64_t second);

#endif
