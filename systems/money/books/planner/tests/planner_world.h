#ifndef SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_WORLD_H
#define SYSTEMS_MONEY_BOOKS_PLANNER_TESTS_PLANNER_WORLD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/money/bank/catalog/bank_catalog.h"
#include "systems/money/books/planner/planner.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"

enum {
    SCENE_EUR = 978,
    SCENE_BGN = 975,
    SCENE_PERSON = 7,
    SCENE_SYSTEM = 2,
    SCENE_SLOT = 5,
    SCENE_TOOL = 9,
    SCENE_NO_KIND = 0xFFFF,
    SCENE_KIND_CARD_SETTLEMENT = 1,
    SCENE_KIND_FEE = 2,
    SCENE_KIND_TRANSFER_IN = 3,
    SCENE_KIND_TRANSFER_OUT = 4,
    SCENE_KIND_OWN_TRANSFER = 5,
    SCENE_KIND_PAYOUT = 6,
    SCENE_KIND_CASH_DEPOSIT = 7,
    SCENE_KIND_CASH_WITHDRAWAL = 8
};

static const int64_t SCENE_TIME_US = 1796400000000000;

typedef struct scene_why {
    uint8_t reason;
    uint8_t undocumented;
    uint8_t each;
    uint8_t reason_cents_given;
    int32_t night;
    uint32_t payee;
    int64_t reason_cents;
    const char *note;
} scene_why;

__attribute__((warn_unused_result)) bool scene_open(void);
void scene_reset(void);
__attribute__((warn_unused_result)) evplan_rc scene_built(evwire_report *found);
__attribute__((warn_unused_result)) const evplan *scene_plan(void);
__attribute__((warn_unused_result)) bankbook_book *scene_book(void);
__attribute__((warn_unused_result)) recon_matches *scene_matches(void);
__attribute__((warn_unused_result)) monthend_months *scene_months(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *scene_ledger(void);
__attribute__((warn_unused_result)) money_invoices_slice *scene_invoices(void);
__attribute__((warn_unused_result)) money_bank_bank *scene_bank(void);
__attribute__((warn_unused_result)) int32_t scene_day(const char *text);

__attribute__((warn_unused_result)) uint8_t scene_account(const char *label, uint8_t kind, uint16_t currency);
__attribute__((warn_unused_result)) uint32_t scene_line(uint8_t account, const char *day, int64_t cents, uint8_t kind);
__attribute__((warn_unused_result)) bool scene_line_texts(uint32_t line, const char *name, const char *reference, const char *party);
__attribute__((warn_unused_result)) bool scene_card_night(uint32_t line, const char *night, uint16_t rows);
__attribute__((warn_unused_result)) uint32_t scene_cash(const char *night, int32_t signed_cents, uint8_t kind, uint8_t category);
__attribute__((warn_unused_result)) uint32_t scene_invoice(int32_t gross_cents, uint8_t kind, const char *number, const char *iban);
__attribute__((warn_unused_result)) bool scene_link(uint32_t invoice, uint8_t paid_by, uint32_t reference);
__attribute__((warn_unused_result)) uint32_t scene_request(int32_t cents, const char *iban, const char *requested_day);
__attribute__((warn_unused_result)) bool scene_request_status(uint32_t request, uint8_t status);

__attribute__((warn_unused_result)) bool planner_scene_fold(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) bool scene_close_month(const char *month_first);
__attribute__((warn_unused_result)) bool scene_void(uint8_t what, uint32_t target, uint8_t reason);
__attribute__((warn_unused_result)) bool scene_void_cash(uint32_t entry);
__attribute__((warn_unused_result)) uint32_t scene_settle(uint32_t line, uint8_t reason);
__attribute__((warn_unused_result)) bool scene_hold(uint32_t line, uint32_t matches, uint32_t reasons);
__attribute__((warn_unused_result)) bool scene_old_month(void);
__attribute__((warn_unused_result)) bool scene_match_world(void);

void direct_time(int64_t time_us);
void direct_drop_reads(bool dropped);
void direct_person(uint32_t person);
__attribute__((warn_unused_result)) bool direct_handle(uint16_t kind, const void *payload, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t direct_count(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t direct_total(void);
__attribute__((warn_unused_result)) bool direct_find(uint16_t kind, uint32_t nth, void *out, size_t bytes);
__attribute__((warn_unused_result)) bool direct_sound(void);
__attribute__((warn_unused_result)) const books_answered *direct_answer(void);
__attribute__((warn_unused_result)) core_str_t direct_answer_text(void);
__attribute__((warn_unused_result)) bool planner_direct_fold_outputs(void);

__attribute__((warn_unused_result)) call_request direct_call(void);
__attribute__((warn_unused_result)) const books_answered *direct_apply(const char *month_first, uint8_t account);
__attribute__((warn_unused_result)) const books_answered *direct_match(const books_match_member *members, uint32_t count, const scene_why *why);
__attribute__((warn_unused_result)) const books_answered *direct_unmatch(uint32_t match, const char *why);
__attribute__((warn_unused_result)) const books_answered *direct_void(uint8_t what, uint32_t target, uint8_t reason);

__attribute__((warn_unused_result)) books_match_member scene_member(uint8_t kind, uint32_t ref);
__attribute__((warn_unused_result)) books_match_member scene_given(uint8_t kind, uint32_t ref, int64_t cents);
__attribute__((warn_unused_result)) scene_why scene_reason(uint8_t reason);
__attribute__((warn_unused_result)) uint8_t direct_note_of(uint32_t member);
__attribute__((warn_unused_result)) uint8_t direct_code_of(uint32_t member);
__attribute__((warn_unused_result)) planner_outcome direct_applied(uint32_t index, uint32_t *item_word);

#endif
