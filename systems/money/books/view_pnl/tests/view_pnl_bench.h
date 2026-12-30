#ifndef SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_BENCH_H
#define SYSTEMS_MONEY_BOOKS_VIEW_PNL_TESTS_VIEW_PNL_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/books/view_pnl/view_pnl.h"

enum {
    VP_SYSTEM = 2,
    VP_SLOT = 5,
    VP_CAPTURE_BYTES = 70000,
    VP_EUR = 978,
    VP_BGN = 975,
    VP_USD = 840,
    VP_READS = 9,
    VP_TAIL_MAX = 4096
};

extern const char vp_not_available[];

typedef struct vp_capture {
    unsigned char bytes[VP_CAPTURE_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint16_t spare;
    uint32_t reserves;
    uint32_t commits;
} vp_capture;

typedef struct vp_direct {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without[VP_READS];
} vp_direct;

typedef struct vp_invoice_seed {
    uint8_t kind;
    uint16_t currency;
    int32_t net_cents;
    int32_t gross_cents;
    const char *tax_day;
    const char *issued_day;
    const char *eik;
    const char *supplier;
} vp_invoice_seed;

typedef struct vp_report_seed {
    uint8_t device;
    uint8_t kind;
    uint8_t source;
    const char *month;
    const int64_t *amounts;
} vp_report_seed;

__attribute__((warn_unused_result)) bool vp_open(void);
void vp_seed_reset(void);
__attribute__((warn_unused_result)) evtest_kit *view_pnl_vp_kit(void);
__attribute__((warn_unused_result)) monthend_months *vp_months(void);
__attribute__((warn_unused_result)) bankbook_book *vp_book(void);
__attribute__((warn_unused_result)) recon_matches *vp_matches(void);
__attribute__((warn_unused_result)) fiscal_book *vp_fiscal(void);
__attribute__((warn_unused_result)) money_ledger_shared_ledger *vp_ledger(void);
__attribute__((warn_unused_result)) money_invoices_slice *vp_invoices(void);
__attribute__((warn_unused_result)) money_sales_shared_sales *vp_sales(void);
__attribute__((warn_unused_result)) money_venue_venue *vp_venue(void);
__attribute__((warn_unused_result)) money_bank_bank *vp_bank(void);
__attribute__((warn_unused_result)) int32_t vp_day(const char *text);
__attribute__((warn_unused_result)) monthcheck_inputs vp_inputs(void);

__attribute__((warn_unused_result)) bool vp_class(const char *eik, uint8_t class_kind);
__attribute__((warn_unused_result)) bool vp_close(const char *month, int64_t decided_s, bool with_figures);
__attribute__((warn_unused_result)) uint32_t vp_invoice(const vp_invoice_seed *seed);
__attribute__((warn_unused_result)) uint32_t vp_reason(const char *month, uint8_t reason, uint8_t undocumented, int64_t cents);
__attribute__((warn_unused_result)) uint32_t vp_invoice_member(const char *month, uint32_t invoice, int64_t cents);
__attribute__((warn_unused_result)) uint8_t vp_device(uint8_t register_kind, uint8_t mirror, const char *from);
__attribute__((warn_unused_result)) bool vp_report(const vp_report_seed *seed);
__attribute__((warn_unused_result)) bool vp_receipt(const char *night, uint8_t reg, int32_t cash, int32_t card);
__attribute__((warn_unused_result)) bool vp_shift(const char *night, uint32_t person, int32_t pay);
__attribute__((warn_unused_result)) bool vp_bank_night(const char *night, int64_t amount_cents, int64_t other_cents);

__attribute__((warn_unused_result)) books_answered view_pnl_vp_answered(uint16_t tool, uint8_t outcome);
__attribute__((warn_unused_result)) books_answered vp_pnl(const char *month, uint8_t view);
__attribute__((warn_unused_result)) books_answered vp_class_answer(uint8_t outcome, uint8_t class_kind);

__attribute__((warn_unused_result)) evtest_rc view_pnl_vp_deliver(const books_answered *answered, const void *tail, uint32_t tail_bytes, bool stored);
__attribute__((warn_unused_result)) bool view_pnl_vp_rendered(core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) bool vp_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) uint32_t vp_outputs(void);
__attribute__((warn_unused_result)) const char *vp_text(const books_answered *answered, const char *tail, bool *is_error);
__attribute__((warn_unused_result)) const char *view_pnl_vp_says(const books_answered *answered, const char *tail);
__attribute__((warn_unused_result)) bool vp_error_is(const books_answered *answered, const char *tail, const char *expected);
__attribute__((warn_unused_result)) bool vp_broken_reply(const books_answered *answered, const char *tail, bool stored);
void vp_direct_run(const books_answered *answered, const vp_direct *given, vp_capture *capture);
__attribute__((warn_unused_result)) bool vp_overflowed(void);

#endif
