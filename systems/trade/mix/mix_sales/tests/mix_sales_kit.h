#ifndef SYSTEMS_TRADE_MIX_MIX_SALES_TESTS_MIX_SALES_KIT_H
#define SYSTEMS_TRADE_MIX_MIX_SALES_TESTS_MIX_SALES_KIT_H

#include <stdint.h>

#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

typedef struct mix_kit_line {
    const char *inventory;
    int32_t quantity_milli;
    int32_t line_cents;
    uint8_t flags;
} mix_kit_line;

typedef struct mix_kit_receipt {
    uint32_t receipt;
    int32_t night;
    uint8_t reg;
    uint8_t count;
    const mix_kit_line *lines;
} mix_kit_receipt;

__attribute__((warn_unused_result)) mix_sales_book *mix_sales_kit_reset(void);
void mix_sales_kit_fold(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint8_t kit_line_status(uint8_t flags);
void mix_sales_kit_lines(const mix_kit_receipt *receipt);
void kit_refund(const mix_kit_receipt *receipt, int32_t total_cents);
void kit_refund_at(const mix_kit_receipt *receipt, int32_t total_cents, int32_t unit_cents);
void kit_lines_raw(const mix_put_receipt_lines *head, uint32_t bytes);
void kit_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
void kit_money_at(uint32_t receipt, int32_t cash_cents, int64_t time_us);
void kit_money(uint32_t receipt, int32_t night, int32_t cash_cents, int32_t tip_cents);
void kit_item(const char *inventory, uint32_t pos_id, uint32_t group);
void kit_item_groups(const char *inventory, uint32_t pos_id, uint8_t count, const uint32_t *groups);
void kit_item_name(uint32_t pos_id, const char *name);
void kit_category(uint32_t group, const char *name);
__attribute__((warn_unused_result)) int64_t kit_utc(int32_t night, int32_t hour);

#endif
