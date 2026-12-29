#ifndef SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_WORLD_H
#define SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_WORLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/rules/rules.h"

enum {
    WORLD_EUR = 978,
    WORLD_BGN = 975,
    WORLD_PERSON = 7,
    WORLD_ACCEPTED = 200,
    WORLD_TEXT_BYTES = 4096,
    WORLD_KIND_CARD_SETTLEMENT = 1,
    WORLD_KIND_FEE = 2,
    WORLD_KIND_TRANSFER_IN = 3,
    WORLD_KIND_TRANSFER_OUT = 4,
    WORLD_KIND_OWN_TRANSFER = 5,
    WORLD_KIND_PAYOUT = 6,
    WORLD_KIND_CASH_DEPOSIT = 7,
    WORLD_KIND_CASH_WITHDRAWAL = 8
};

void rules_world_reset(void);
__attribute__((warn_unused_result)) const rules_inputs *world_inputs(void);
void world_use_draft(bool used);
__attribute__((warn_unused_result)) bankbook_book *rules_world_book(void);
__attribute__((warn_unused_result)) recon_matches *world_matches(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *world_ledger(void);
__attribute__((warn_unused_result)) money_invoices_slice *world_invoices(void);
__attribute__((warn_unused_result)) money_bank_bank *world_bank(void);
__attribute__((warn_unused_result)) recon_draft *world_draft(void);
__attribute__((warn_unused_result)) recon_closed *rules_world_closed(void);
__attribute__((warn_unused_result)) int32_t rules_world_day(const char *text);

__attribute__((warn_unused_result)) uint8_t rules_world_account(const char *label, uint8_t kind, uint16_t currency);
__attribute__((warn_unused_result)) uint32_t rules_world_line(uint8_t account, const char *day, int64_t cents, uint8_t kind);
__attribute__((warn_unused_result)) bool world_line_texts(uint32_t line, const char *name, const char *reference, const char *party);
__attribute__((warn_unused_result)) bool world_card_night(uint32_t line, const char *night, uint16_t rows);
__attribute__((warn_unused_result)) bool rules_world_void_line(uint32_t line);

__attribute__((warn_unused_result)) uint32_t rules_world_cash(const char *night, int32_t signed_cents, uint8_t kind, uint8_t category);
__attribute__((warn_unused_result)) bool rules_world_void_cash(uint32_t entry);

__attribute__((warn_unused_result)) uint32_t rules_world_invoice(int32_t gross_cents, uint8_t kind, const char *number, const char *iban);
__attribute__((warn_unused_result)) bool world_invoice_day(uint32_t invoice, const char *day);
__attribute__((warn_unused_result)) bool world_link_cash(uint32_t invoice, uint32_t entry);
__attribute__((warn_unused_result)) bool world_link_request(uint32_t invoice, uint32_t request);
__attribute__((warn_unused_result)) uint32_t world_request(int32_t cents, const char *iban, const char *requested_day);
__attribute__((warn_unused_result)) bool world_request_status(uint32_t request, uint8_t status);

__attribute__((warn_unused_result)) uint8_t world_add_member(const books_recon_member_added *member);
__attribute__((warn_unused_result)) uint8_t rules_world_add(uint32_t match, uint8_t kind, uint32_t ref, int64_t cents);
__attribute__((warn_unused_result)) uint8_t world_add_reason(uint32_t match, uint8_t reason, int64_t cents);
__attribute__((warn_unused_result)) bool world_draft_member(uint8_t kind, uint32_t ref, int64_t cents);

__attribute__((warn_unused_result)) rules_range rules_world_month(const char *month_first, uint8_t account, uint8_t source);
__attribute__((warn_unused_result)) const char *world_items(const rules_range *range);
__attribute__((warn_unused_result)) const char *world_item(uint32_t item, uint8_t source);
__attribute__((warn_unused_result)) const char *world_plan(uint32_t item, uint8_t source);
__attribute__((warn_unused_result)) const char *world_apply(const rules_range *range);
__attribute__((warn_unused_result)) uint32_t world_commit(uint32_t item, uint8_t source);
__attribute__((warn_unused_result)) bool world_old_month(void);

#endif
