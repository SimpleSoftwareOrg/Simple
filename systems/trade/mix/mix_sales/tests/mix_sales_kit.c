#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"

static mix_sales_state kit_state;
static unsigned char kit_payload[sizeof(mix_put_receipt_lines) + MIX_LINES_MAX * sizeof(mix_receipt_line)];

mix_sales_book *mix_sales_kit_reset(void) {
    memset(&kit_state, 0, sizeof kit_state);
    return &kit_state.book;
}

void mix_sales_kit_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    kit_fold_at(kind, payload, bytes, 0);
}

void kit_fold_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    const ev_selector *selector = &mix_sales_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) fold->fold(&kit_state, &head, payload);
    }
}

int64_t kit_utc(int32_t night, int32_t hour) {
    return eutime_night_start_utc(night, MIX_SALES_UTC_OFFSET_S) + ((int64_t)hour + 12) * 3600;
}

static void full_text(char *into, const char *from, size_t bytes) {
    size_t length = strlen(from);
    memcpy(into, from, length < bytes ? length : bytes);
}

void kit_lines_raw(const mix_put_receipt_lines *head, uint32_t bytes) {
    memcpy(kit_payload, head, sizeof *head);
    mix_sales_kit_fold(MIX_PUT_RECEIPT_LINES, kit_payload, bytes);
}

uint8_t kit_line_status(uint8_t flags) {
    return (flags & MIX_KEPT_VOID) != 0u ? MIX_STATUS_DELETED : MIX_STATUS_NORMAL;
}

static void fold_lines(const mix_kit_receipt *receipt, mix_put_receipt_lines head, int32_t unit_cents) {
    for (uint8_t index = 0; index < receipt->count; index++) {
        mix_receipt_line line = {.quantity_milli = receipt->lines[index].quantity_milli, .line_cents = receipt->lines[index].line_cents,
                                 .unit_cents = receipt->lines[index].line_cents != 0 ? unit_cents : 0,
                                 .line_status = kit_line_status(receipt->lines[index].flags),
                                 .line_flags = receipt->lines[index].flags & MIX_LINE_FLAGS_ALL};
        full_text(line.inventory, receipt->lines[index].inventory, sizeof line.inventory);
        memcpy(kit_payload + sizeof head + index * sizeof line, &line, sizeof line);
    }
    memcpy(kit_payload, &head, sizeof head);
    mix_sales_kit_fold(MIX_PUT_RECEIPT_LINES, kit_payload, sizeof head + receipt->count * sizeof(mix_receipt_line));
}

static mix_put_receipt_lines head_of(const mix_kit_receipt *receipt) {
    return (mix_put_receipt_lines){.receipt = receipt->receipt, .night = receipt->night, .complete_utc = kit_utc(receipt->night, 2),
                                   .cash_register = receipt->reg, .status = 1, .kind = 1, .parts = 1, .line_count = receipt->count};
}

void mix_sales_kit_lines(const mix_kit_receipt *receipt) {
    fold_lines(receipt, head_of(receipt), 0);
}

void kit_refund_at(const mix_kit_receipt *receipt, int32_t total_cents, int32_t unit_cents) {
    mix_put_receipt_lines head = head_of(receipt);
    head.kind = MIX_KIND_REFUND;
    head.flags = MIX_FLAG_TOTAL_KNOWN;
    head.total_cents = total_cents;
    fold_lines(receipt, head, unit_cents);
}

void kit_refund(const mix_kit_receipt *receipt, int32_t total_cents) {
    kit_refund_at(receipt, total_cents, 0);
}

void kit_money_at(uint32_t receipt, int32_t cash_cents, int64_t time_us) {
    money_sales_receipt event = {.receipt = receipt, .night = 20462, .complete_utc = kit_utc(20462, 3), .cash_cents = cash_cents,
                                 .reg = 2, .status = 2, .kind = 1};
    kit_fold_at(TRADE_FOREIGN_MONEY_SALES_RECEIPT_SET, &event, sizeof event, time_us);
}

void kit_money(uint32_t receipt, int32_t night, int32_t cash_cents, int32_t tip_cents) {
    money_sales_receipt event = {.receipt = receipt, .night = night, .complete_utc = kit_utc(night, 3), .cash_cents = cash_cents,
                                 .tip_cents = tip_cents, .reg = 2, .status = 1, .kind = 1};
    mix_sales_kit_fold(TRADE_FOREIGN_MONEY_SALES_RECEIPT_SET, &event, sizeof event);
}

void kit_item(const char *inventory, uint32_t pos_id, uint32_t group) {
    kit_item_groups(inventory, pos_id, group != 0 ? 1 : 0, &group);
}

void kit_item_groups(const char *inventory, uint32_t pos_id, uint8_t count, const uint32_t *groups) {
    pos_put_item event = {.pos_id = pos_id, .price_cents = 450, .n_groups = count, .status = 1};
    memcpy(event.groups, groups, count * sizeof groups[0]);
    full_text(event.inv, inventory, sizeof event.inv);
    mix_sales_kit_fold(TRADE_FOREIGN_POS_PUT_ITEM, &event, sizeof event);
}

void kit_item_name(uint32_t pos_id, const char *name) {
    pos_put_name event = {.pos_id = pos_id};
    full_text(event.name, name, sizeof event.name);
    mix_sales_kit_fold(TRADE_FOREIGN_POS_PUT_ITEM_NAME, &event, sizeof event);
}

void kit_category(uint32_t group, const char *name) {
    pos_group event = {.group = group};
    full_text(event.name, name, sizeof event.name);
    mix_sales_kit_fold(TRADE_FOREIGN_POS_PUT_CATEGORY_NAME, &event, sizeof event);
}
