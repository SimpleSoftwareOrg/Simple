#ifndef APPS_CLUB_FACE_FACE_COLLECT_DAY_H
#define APPS_CLUB_FACE_FACE_COLLECT_DAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/face/keycard/keycard.h"
#include "apps/club/face/goods/face_goods.h"
#include "apps/club/face/system/system_card.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/face/face.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"
#include "systems/money/bank/view_card/view_card_sheet.h"
#include "systems/money/money/costs_month/costs_month.h"
#include "systems/money/money/view_costs/view_costs_sheet.h"
#include "systems/money/money/view_gaps/view_gaps_sheet.h"
#include "systems/money/money/view_table/view_table_sheet.h"
#include "systems/money/money/view_till/view_till_sheet.h"
#include "systems/money/pos/view_categories/view_categories.h"
#include "systems/money/pos/view_products/view_products.h"
#include "systems/posting/editorial/posting_view/posting_view_sheets.h"
#include "systems/trade/mix/mix_attend/mix_attend_sheets.h"
#include "systems/trade/mix/mix_views/mix_views_sheets.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

typedef struct face_day_scratch {
    calendar_view_scratch calendar;
    view_shifts_scratch shifts;
    view_shifts_overlaps overlaps;
    view_categories_scratch categories;
    view_products_scratch products;
    knowhow_keep_scratch knowhow;
    posting_view_scratch posts;
    view_table_scratch table;
    mix_views_bar_scratch bar_sold;
    mix_attend_door_scratch door_sold;
    view_costs_scratch costs;
    costs_month_scratch month_scratch;
    costs_month month;
    costs_gaps gaps;
    view_till_days till;
    view_gaps_open gaps_open;
    face_goods_scratch goods;
    view_card_sheet_work card_check;
} face_day_scratch;

typedef struct face_day_from {
    void *context;
    const void *(*state)(void *context, const char *name, size_t bytes);
    face_day_scratch *scratch;
} face_day_from;

typedef struct face_day_ask {
    const face_look *look;
    const json_value_t *arguments;
    const keycard_ask *keys;
    const system_card_facts *system;
    core_str_t after;
    int64_t now_utc;
    uint32_t person;
    uint32_t rows;
    bool tonight_drawn;
    bool owner;
    bool viewer;
    bool may_press;
    bool lead;
    bool costs;
    bool costs_page;
    uint8_t reserved[1];
} face_day_ask;

typedef struct face_day_answer {
    unsigned char *place;
    uint32_t capacity;
    uint32_t bytes;
    uint32_t before;
    bool gone;
    uint8_t reserved[3];
} face_day_answer;

__attribute__((warn_unused_result)) bool face_day_works_tonight(const face_day_from *from, const face_day_ask *ask);
__attribute__((warn_unused_result)) bool face_collect_day(const face_day_from *from, const face_day_ask *ask, face_day_answer *answer);

#endif
