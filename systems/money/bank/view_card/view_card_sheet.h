#ifndef SYSTEMS_MONEY_BANK_VIEW_CARD_VIEW_CARD_SHEET_H
#define SYSTEMS_MONEY_BANK_VIEW_CARD_VIEW_CARD_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/money/bank/cardpay/cardpay.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_sales_shared/money_sales_shared.h"

enum {
    VIEW_CARD_SHEET_NIGHT_MIN = 10957,
    VIEW_CARD_SHEET_NIGHT_MAX = 47481,
    VIEW_CARD_SHEET_GROUPS_MAX = 12,
    VIEW_CARD_GROUP_TIMES_MAX = 8,
    VIEW_CARD_GROUPS_CAP = CARDPAY_NIGHT_SALES_MAX,
    VIEW_CARD_GROUP_BYTES = 56,
    VIEW_CARD_SHEET_WORK_BYTES = 77952
};

typedef struct view_card_group {
    int32_t cents;
    uint32_t times_count;
    int64_t sum_cents;
    int64_t first_at;
    int64_t last_at;
    uint32_t line_bytes;
    uint16_t sample_count;
    uint16_t sample[VIEW_CARD_GROUP_TIMES_MAX];
    uint16_t reserved;
} view_card_group;

typedef struct view_card_groups {
    view_card_group items[VIEW_CARD_GROUPS_CAP];
    uint32_t count;
    uint32_t reserved;
} view_card_groups;

typedef struct view_card_sheet_work {
    cardpay_match match;
    view_card_groups groups;
} view_card_sheet_work;

typedef struct view_card_sheet_read {
    const money_bank_bank *bank;
    const money_sales_shared_sales *sales;
    view_card_sheet_work *work;
    int32_t night;
    uint8_t reserved[4];
} view_card_sheet_read;

_Static_assert(sizeof(view_card_group) == VIEW_CARD_GROUP_BYTES, "a group row is 56 bytes");
_Static_assert(sizeof(view_card_sheet_work) == VIEW_CARD_SHEET_WORK_BYTES, "sheet work is 77,952 bytes");

extern const rows_table view_card_sheet_night_table;
extern const rows_table view_card_check_table;

__attribute__((warn_unused_result)) bool view_card_sheet_night_collect(const view_card_sheet_read *read,
                                                                       unsigned char *place, uint32_t capacity,
                                                                       uint32_t *bytes);
__attribute__((warn_unused_result)) bool view_card_check_collect(const view_card_sheet_read *read,
                                                                 unsigned char *place, uint32_t capacity,
                                                                 uint32_t *bytes);

#endif
