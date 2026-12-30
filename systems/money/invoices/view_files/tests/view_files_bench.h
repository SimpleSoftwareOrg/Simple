#ifndef SYSTEMS_MONEY_INVOICES_VIEW_FILES_TESTS_VIEW_FILES_BENCH_H
#define SYSTEMS_MONEY_INVOICES_VIEW_FILES_TESTS_VIEW_FILES_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/invoices/view_files/view_files.h"
#include "systems/money/shared/money_bank/money_bank.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum {
    VFB_ANA = 1,
    VFB_BORIS = 2,
    VFB_VERA = 3,
    VFB_UNKNOWN = 9,
    VFB_TEXT_MAX = 4300,
    VFB_BOOK_BYTES = 70000,
    VFB_HOUR_S = 3600,
    VFB_MINUTE_S = 60
};

typedef struct vfb_reply {
    bool is_error;
    const char *text;
} vfb_reply;

typedef struct vfb_tail {
    const char *text;
    const char *path;
    const char *drive_id;
} vfb_tail;

typedef struct vfb_file {
    uint32_t seed;
    const char *path;
    const char *drive_id;
    int64_t modified_utc;
    const char *md5;
    uint32_t size;
    uint8_t mime;
} vfb_file;

typedef struct vfb_reading {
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
} vfb_reading;

typedef struct vfb_correction {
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
} vfb_correction;

typedef struct vfb_cash_entry {
    int32_t night;
    int32_t cents;
    uint8_t direction;
    uint8_t kind;
    const char *counterparty;
} vfb_cash_entry;

typedef struct vfb_direct_run {
    unsigned char bytes[VFB_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t reads_missing;
} vfb_direct_run;

__attribute__((warn_unused_result)) bool vfb_open(void);
__attribute__((warn_unused_result)) bool vfb_reset(void);
__attribute__((warn_unused_result)) evtest_kit *vfb_kit(void);

__attribute__((warn_unused_result)) money_invoices_slice *vfb_invoices(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *vfb_ledger(void);
__attribute__((warn_unused_result)) money_bank_bank *vfb_bank(void);
__attribute__((warn_unused_result)) money_venue_venue *vfb_venue(void);

__attribute__((warn_unused_result)) int32_t vfb_day(const char *date);
__attribute__((warn_unused_result)) int64_t vfb_local(const char *date, int32_t hour, int32_t minute);
void vfb_set_now(int64_t seconds);
void vfb_set_time_us(int64_t time_us);
void vfb_hold(bool hold);
__attribute__((warn_unused_result)) int64_t vfb_time_us(void);

__attribute__((warn_unused_result)) uint32_t vfb_filler(uint32_t seed);
__attribute__((warn_unused_result)) bool vfb_fillers(uint32_t count);
__attribute__((warn_unused_result)) uint32_t vfb_add_file(const vfb_file *file);
__attribute__((warn_unused_result)) vfb_reading vfb_reading_of(uint32_t invoice, const char *eik, const char *issue_date, int32_t gross_cents);
__attribute__((warn_unused_result)) bool vfb_read(const vfb_reading *reading);
__attribute__((warn_unused_result)) uint32_t vfb_invoice(uint32_t seed, const char *eik, const char *issue_date, int32_t gross_cents);
__attribute__((warn_unused_result)) bool vfb_correct(const vfb_correction *correction);
__attribute__((warn_unused_result)) bool vfb_mark(uint32_t invoice, uint32_t person, const char *note);
__attribute__((warn_unused_result)) bool vfb_pay(uint32_t invoice, uint8_t paid_by, uint32_t reference, const char *note);
__attribute__((warn_unused_result)) bool vfb_text_set(uint32_t invoice, uint8_t field, const char *text);
__attribute__((warn_unused_result)) bool vfb_fold_raw(uint16_t kind, const void *fixed, uint32_t fixed_bytes, const char *tail);
__attribute__((warn_unused_result)) money_invoices_record *vfb_record(uint32_t invoice);

__attribute__((warn_unused_result)) uint32_t vfb_cash(const vfb_cash_entry *entry);
__attribute__((warn_unused_result)) bool vfb_void_cash(uint32_t entry);
__attribute__((warn_unused_result)) uint32_t vfb_request(uint8_t status);
__attribute__((warn_unused_result)) bool vfb_set_request(uint32_t request, uint8_t status);
__attribute__((warn_unused_result)) bool vfb_person(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool vfb_seed_people(void);

__attribute__((warn_unused_result)) invoices_answered_files vfb_answered(uint16_t tool, uint8_t outcome);
__attribute__((warn_unused_result)) invoices_answered_files vfb_waiting(bool include_unreadable, uint32_t offset);
__attribute__((warn_unused_result)) invoices_answered_files vfb_done(uint16_t tool, uint32_t invoice, uint8_t result);
__attribute__((warn_unused_result)) invoices_answered_files vfb_refused(uint16_t tool, uint32_t invoice, uint8_t reason);

__attribute__((warn_unused_result)) evtest_rc vfb_deliver(const invoices_answered_files *answered, const vfb_tail *tail);
__attribute__((warn_unused_result)) evtest_rc vfb_deliver_bytes(const invoices_answered_files *answered, const unsigned char *tail, uint32_t length);
__attribute__((warn_unused_result)) bool vfb_rendered(core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) const char *vfb_run(const invoices_answered_files *answered, const vfb_tail *tail, bool *is_error);
__attribute__((warn_unused_result)) const char *vfb_ok(const invoices_answered_files *answered);
__attribute__((warn_unused_result)) const char *vfb_error(const invoices_answered_files *answered);
__attribute__((warn_unused_result)) const char *vfb_ok_with(const invoices_answered_files *answered, const vfb_tail *tail);
__attribute__((warn_unused_result)) const char *vfb_error_with(const invoices_answered_files *answered, const vfb_tail *tail);
__attribute__((warn_unused_result)) bool vfb_story(void);
__attribute__((warn_unused_result)) bool vfb_story_until_412(void);
__attribute__((warn_unused_result)) const char *vfb_error(const invoices_answered_files *answered);
__attribute__((warn_unused_result)) const char *vfb_text(void);
__attribute__((warn_unused_result)) size_t vfb_text_bytes(void);
__attribute__((warn_unused_result)) bool vfb_is_error(void);
__attribute__((warn_unused_result)) bool vfb_has(const char *part);
__attribute__((warn_unused_result)) bool vfb_starts(const char *prefix);
__attribute__((warn_unused_result)) const char *vfb_line(size_t line);
__attribute__((warn_unused_result)) size_t vfb_lines(void);
__attribute__((warn_unused_result)) bool vfb_reply_is(const invoices_answered_files *answered, const vfb_tail *tail, const vfb_reply *reply);
__attribute__((warn_unused_result)) bool vfb_payload_is(const unsigned char *payload, uint32_t bytes, const vfb_reply *reply, core_str_t text);

void vfb_direct(const invoices_answered_files *answered, const char *tail, uint32_t tail_bytes, vfb_direct_run *run);
__attribute__((warn_unused_result)) bool vfb_direct_text(const vfb_direct_run *run, core_str_t *text, bool *is_error);

#endif
