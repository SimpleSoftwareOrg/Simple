#ifndef SYSTEMS_MONEY_INVOICES_VIEW_LIST_TESTS_VIEW_LIST_BENCH_H
#define SYSTEMS_MONEY_INVOICES_VIEW_LIST_TESTS_VIEW_LIST_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/invoices/lines_book/lines_book.h"
#include "systems/money/invoices/view_list/view_list.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VLB_ANA = 1,
    VLB_BORIS = 2,
    VLB_VERA = 3,
    VLB_UNKNOWN = 9,
    VLB_TEXT_MAX = 4300,
    VLB_BOOK_BYTES = 70000,
    VLB_HOUR_S = 3600,
    VLB_MINUTE_S = 60
};

typedef struct vlb_reply {
    bool is_error;
    const char *text;
} vlb_reply;

typedef struct vlb_file {
    uint32_t seed;
    const char *path;
    const char *drive_id;
    int64_t modified_utc;
    const char *md5;
    uint32_t size;
    uint8_t mime;
} vlb_file;

typedef struct vlb_reading {
    uint32_t invoice;
    const char *supplier;
    const char *number;
    const char *vat_no;
    const char *note;
    const char *eik;
    const char *bic;
    const char *iban;
    int32_t issued_day;
    int32_t tax_day;
    int32_t due_day;
    int32_t net_cents;
    int32_t vat_cents;
    int32_t gross_cents;
    uint16_t currency;
    uint16_t review;
    uint8_t outcome;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t confidence[INVOICES_FIELDS];
} vlb_reading;

typedef struct vlb_correction {
    uint32_t invoice;
    uint32_t person;
    uint16_t fields;
    const char *supplier;
    const char *number;
    const char *iban;
    int32_t gross_cents;
    int32_t issued_day;
    uint8_t kind;
    uint8_t method;
    uint8_t flags;
    uint8_t text_missing;
} vlb_correction;

typedef struct vlb_cash_entry {
    int32_t night;
    int32_t cents;
    uint8_t direction;
    uint8_t kind;
    const char *counterparty;
} vlb_cash_entry;

typedef struct vlb_direct_run {
    unsigned char bytes[VLB_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t reads_missing;
    bool with_scratch;
} vlb_direct_run;

__attribute__((warn_unused_result)) bool vlb_open(void);
__attribute__((warn_unused_result)) bool vlb_reset(void);
__attribute__((warn_unused_result)) evtest_kit *vlb_kit(void);

__attribute__((warn_unused_result)) money_invoices_slice *vlb_invoices(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *vlb_ledger(void);
__attribute__((warn_unused_result)) money_bank_bank *vlb_bank(void);
__attribute__((warn_unused_result)) money_venue_venue *vlb_venue(void);
__attribute__((warn_unused_result)) lines_book_book *vlb_lines_book(void);

__attribute__((warn_unused_result)) int32_t vlb_day(const char *date);
__attribute__((warn_unused_result)) int64_t vlb_local(const char *date, int32_t hour, int32_t minute);
void vlb_set_now(int64_t seconds);
void vlb_set_time_us(int64_t time_us);
void vlb_hold(bool hold);
__attribute__((warn_unused_result)) int64_t vlb_time_us(void);

__attribute__((warn_unused_result)) uint32_t vlb_filler(uint32_t seed);
__attribute__((warn_unused_result)) bool vlb_fillers(uint32_t count);
__attribute__((warn_unused_result)) uint32_t vlb_add_file(const vlb_file *file);
__attribute__((warn_unused_result)) vlb_reading vlb_reading_of(uint32_t invoice, const char *eik, const char *issue_date, int32_t gross_cents);
__attribute__((warn_unused_result)) bool vlb_read(const vlb_reading *reading);
__attribute__((warn_unused_result)) uint32_t vlb_invoice(uint32_t seed, const char *eik, const char *issue_date, int32_t gross_cents);
__attribute__((warn_unused_result)) bool vlb_correct(const vlb_correction *correction);
__attribute__((warn_unused_result)) bool vlb_mark(uint32_t invoice, uint32_t person, const char *note);
__attribute__((warn_unused_result)) bool vlb_pay(uint32_t invoice, uint8_t paid_by, uint32_t reference, const char *note);
__attribute__((warn_unused_result)) bool vlb_text_set(uint32_t invoice, uint8_t field, const char *text);
__attribute__((warn_unused_result)) bool vlb_fold_raw(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
__attribute__((warn_unused_result)) money_invoices_record *vlb_record(uint32_t invoice);

__attribute__((warn_unused_result)) uint32_t vlb_cash(const vlb_cash_entry *entry);
__attribute__((warn_unused_result)) bool vlb_void_cash(uint32_t entry);
__attribute__((warn_unused_result)) uint32_t vlb_request(uint8_t status);
__attribute__((warn_unused_result)) bool vlb_set_request(uint32_t request, uint8_t status);
__attribute__((warn_unused_result)) bool vlb_person(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool vlb_seed_people(void);

__attribute__((warn_unused_result)) invoices_answered_list vlb_answered(uint16_t tool, uint8_t outcome);
__attribute__((warn_unused_result)) invoices_answered_list vlb_list(uint8_t status, const char *from_date, const char *to_date, uint32_t offset);
__attribute__((warn_unused_result)) invoices_answered_list vlb_get_invoice(uint32_t invoice);
__attribute__((warn_unused_result)) invoices_answered_list vlb_get_md5(uint32_t invoice, uint8_t last_byte);
__attribute__((warn_unused_result)) invoices_answered_list vlb_done(uint16_t tool, uint32_t invoice);
__attribute__((warn_unused_result)) invoices_answered_list vlb_refused(uint16_t tool, uint32_t invoice, uint8_t reason);

__attribute__((warn_unused_result)) evtest_rc vlb_deliver(const invoices_answered_list *answered, const char *text, const char *supplier);
__attribute__((warn_unused_result)) evtest_rc vlb_deliver_lines(const invoices_answered_lines *answered, const char *text);
__attribute__((warn_unused_result)) evtest_rc vlb_deliver_bytes(const invoices_answered_list *answered, const unsigned char *tail, uint32_t length);
__attribute__((warn_unused_result)) bool vlb_rendered(core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) const char *vlb_run(const invoices_answered_list *answered, const char *text, bool *is_error);
__attribute__((warn_unused_result)) const char *vlb_ok(const invoices_answered_list *answered);
__attribute__((warn_unused_result)) const char *vlb_listed(const invoices_answered_list *answered, const char *supplier);
__attribute__((warn_unused_result)) bool vlb_story(void);
__attribute__((warn_unused_result)) bool vlb_story_until_412(void);
__attribute__((warn_unused_result)) const char *vlb_error(const invoices_answered_list *answered);
__attribute__((warn_unused_result)) const char *vlb_text(void);
__attribute__((warn_unused_result)) size_t vlb_text_bytes(void);
__attribute__((warn_unused_result)) bool vlb_is_error(void);
__attribute__((warn_unused_result)) bool vlb_has(const char *part);
__attribute__((warn_unused_result)) bool vlb_starts(const char *prefix);
__attribute__((warn_unused_result)) const char *vlb_line(size_t line);
__attribute__((warn_unused_result)) size_t vlb_lines(void);
__attribute__((warn_unused_result)) bool vlb_reply_is(const invoices_answered_list *answered, const char *text, const vlb_reply *reply);
__attribute__((warn_unused_result)) bool vlb_payload_is(const unsigned char *payload, uint32_t bytes, const vlb_reply *reply, core_str_t text);

void vlb_direct(const invoices_answered_list *answered, const char *tail, uint32_t tail_bytes, vlb_direct_run *run);
__attribute__((warn_unused_result)) bool vlb_direct_text(const vlb_direct_run *run, core_str_t *text, bool *is_error);

#endif
