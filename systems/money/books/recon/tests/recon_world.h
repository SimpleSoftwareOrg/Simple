#ifndef SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_WORLD_H
#define SYSTEMS_MONEY_BOOKS_RECON_TESTS_RECON_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/recon/recon.h"

enum {
    WORLD_PERSON = 61,
    WORLD_EUR = 978,
    WORLD_BGN = 975,
    WORLD_USD = 840,
    WORLD_MAIN = 1,
    WORLD_LEVA = 2,
    WORLD_DOLLAR = 3,
    WORLD_WALLET = 4,
    WORLD_LINES = 1024,
    WORLD_NOTHING = 100,
    WORLD_ACCEPTED = 101
};

static const int64_t WORLD_SECONDS = 1793966400;

__attribute__((warn_unused_result)) recon_matches *world_book(void);
__attribute__((warn_unused_result)) const recon_reads *world_reads(void);
__attribute__((warn_unused_result)) money_invoices_slice *recon_world_invoices(void);
__attribute__((warn_unused_result)) recon_closed *world_closed(void);
__attribute__((warn_unused_result)) int32_t recon_world_day(const char *text);
void world_setup(void);
__attribute__((warn_unused_result)) bool world_transit_agrees(void);

__attribute__((warn_unused_result)) uint32_t world_line(uint8_t account, const char *day, int64_t amount);
__attribute__((warn_unused_result)) bool world_void_line(uint32_t line);
__attribute__((warn_unused_result)) recon_line world_line_facts(uint32_t line);
__attribute__((warn_unused_result)) uint32_t world_lines(void);
__attribute__((warn_unused_result)) uint32_t world_cash(const char *night, uint8_t direction, int32_t amount);
__attribute__((warn_unused_result)) uint32_t world_correction(const char *night, uint8_t direction, int32_t amount);
void world_void_cash(uint32_t entry);
__attribute__((warn_unused_result)) uint32_t world_invoice(uint8_t kind, int32_t gross, uint16_t currency);
__attribute__((warn_unused_result)) uint32_t recon_world_request(int32_t amount, uint8_t status);
void world_link(uint32_t invoice, uint32_t request);
__attribute__((warn_unused_result)) bool recon_world_close_month(const char *month_first);
__attribute__((warn_unused_result)) bool world_reopen_month(const char *month_first);

__attribute__((warn_unused_result)) books_recon_member_added world_member(uint32_t match, uint8_t kind, uint32_t ref, int64_t amount);
__attribute__((warn_unused_result)) books_recon_member_added world_reason(uint32_t match, uint8_t reason, int64_t amount);
__attribute__((warn_unused_result)) recon_candidate world_candidate(const books_recon_member_added *member, const char *note);
__attribute__((warn_unused_result)) uint8_t world_add(const books_recon_member_added *member);
__attribute__((warn_unused_result)) uint8_t world_add_note(const books_recon_member_added *member, const char *note);
__attribute__((warn_unused_result)) uint8_t world_dissolve(uint32_t match, const char *why);
__attribute__((warn_unused_result)) uint8_t world_dissolve_as(const recon_dissolving *dissolving);
__attribute__((warn_unused_result)) recon_dissolving world_dissolving(uint32_t match, const char *why);

void world_fold_member(const books_recon_member_added *member, const char *note);
void world_fold_dissolved(const books_recon_dissolved *dissolved, const char *why);
void world_fold_text(uint32_t match, uint8_t field, const char *text);
void world_fold_rejected(const books_recon_rejected *rejected);

void world_log_start(void);
void world_log_stop(void);
void world_log_put(uint16_t kind, const void *fixed, uint32_t fixed_len, ev_bytes tail);
__attribute__((warn_unused_result)) uint32_t world_log_count(void);
__attribute__((warn_unused_result)) bool world_log_entry(uint32_t index, ev_head *head, const unsigned char **payload);

#endif
