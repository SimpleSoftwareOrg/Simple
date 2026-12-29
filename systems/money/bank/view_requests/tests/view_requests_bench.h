#ifndef SYSTEMS_MONEY_BANK_VIEW_REQUESTS_TESTS_VIEW_REQUESTS_BENCH_H
#define SYSTEMS_MONEY_BANK_VIEW_REQUESTS_TESTS_VIEW_REQUESTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/money/bank/view_requests/view_requests.h"

enum {
    RQB_SYSTEM = 2,
    RQB_UTC_OFFSET = 7200,
    RQB_BOOK_BYTES = 70000,
    RQB_TEXT_BYTES = 4096,
    RQB_ANA = 1,
    RQB_BORIS = 2,
    RQB_NOT_NAMED = 3,
    RQB_CONN_HIGH = 0x22334455
};

extern const char rqb_ice_id[];
extern const char rqb_sound_id[];
extern const char rqb_ice_iban[];
extern const char rqb_sound_iban[];
extern const char rqb_other_iban[];

typedef struct rqb_book {
    unsigned char bytes[RQB_BOOK_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
} rqb_book;

typedef struct rqb_new {
    uint32_t person;
    uint32_t reserved;
    const char *iban;
    const char *due;
    const char *reason;
    int32_t cents;
    uint32_t reserved_more;
} rqb_new;

typedef struct rqb_direct {
    const char *tail;
    uint32_t tail_bytes;
    bool without_scratch;
    bool without_bank;
    bool without_invoices;
    bool without_venue;
    bool without_wallet;
    bool without_reasons;
    int64_t time_us;
} rqb_direct;

__attribute__((warn_unused_result)) bool rqb_open(void);
__attribute__((warn_unused_result)) evtest_kit *rqb_kit(void);
__attribute__((warn_unused_result)) money_bank_bank *rqb_bank(void);
__attribute__((warn_unused_result)) money_invoices_slice *rqb_invoices(void);
__attribute__((warn_unused_result)) money_venue_venue *rqb_venue(void);
__attribute__((warn_unused_result)) wallet_book *rqb_wallet(void);
__attribute__((warn_unused_result)) payreq_reasons *rqb_reasons(void);
__attribute__((warn_unused_result)) int32_t rqb_day(const char *date);
__attribute__((warn_unused_result)) int64_t rqb_local(const char *date, int32_t hour, int32_t minute);
void rqb_set_now(int64_t utc);
__attribute__((warn_unused_result)) int64_t rqb_now(void);
__attribute__((warn_unused_result)) const char *rqb_line(const char *text, size_t index);
__attribute__((warn_unused_result)) size_t rqb_lines(const char *text);

__attribute__((warn_unused_result)) bool rqb_person(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool rqb_payee(const char *account, const char *iban, const char *friendly, const char *name);
__attribute__((warn_unused_result)) bool rqb_payee_flagged(const char *account, const char *iban, uint8_t flags);
__attribute__((warn_unused_result)) bool rqb_request(uint32_t person, const char *iban, int32_t cents, const char *due);
__attribute__((warn_unused_result)) bool rqb_add(const rqb_new *made);
__attribute__((warn_unused_result)) bool rqb_mark(uint32_t request, uint32_t person, const char *paid);
__attribute__((warn_unused_result)) bool rqb_cancel(uint32_t request, uint32_t person);
__attribute__((warn_unused_result)) bool rqb_reason_set(uint32_t request, const char *text);
__attribute__((warn_unused_result)) uint32_t rqb_invoice(int32_t gross_cents, uint8_t kind);
__attribute__((warn_unused_result)) bool rqb_link(uint32_t invoice, uint32_t request);
__attribute__((warn_unused_result)) bool rqb_story_two(void);

__attribute__((warn_unused_result)) bank_answered_requests rqb_answered(uint16_t tool, uint8_t outcome);
__attribute__((warn_unused_result)) bank_answered_requests rqb_list(const char *status, uint32_t request, uint32_t offset);
__attribute__((warn_unused_result)) bank_answered_requests rqb_done(uint16_t tool, uint32_t request);
__attribute__((warn_unused_result)) bank_answered_requests rqb_refused(uint16_t tool, uint8_t refusal);

__attribute__((warn_unused_result)) evtest_rc rqb_deliver(const bank_answered_requests *answered, const char *tail, bool stored);
__attribute__((warn_unused_result)) bool rqb_rendered(core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) bool rqb_render_payload(const unsigned char *payload, uint32_t bytes, core_str_t *text, bool *is_error);
__attribute__((warn_unused_result)) const char *rqb_text(const bank_answered_requests *answered, const char *tail, bool *is_error);
__attribute__((warn_unused_result)) bool rqb_says(const bank_answered_requests *answered, const char *tail, const char *expected);
__attribute__((warn_unused_result)) bool rqb_errors(const bank_answered_requests *answered, const char *tail, const char *expected);
__attribute__((warn_unused_result)) bool rqb_broken_reply(const bank_answered_requests *answered, const char *tail, bool stored);
void rqb_direct_run(const bank_answered_requests *answered, const rqb_direct *given, rqb_book *book);
__attribute__((warn_unused_result)) size_t rqb_text_length(void);

#endif
