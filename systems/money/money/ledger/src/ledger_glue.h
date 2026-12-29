#ifndef SYSTEMS_MONEY_MONEY_LEDGER_SRC_LEDGER_GLUE_H
#define SYSTEMS_MONEY_MONEY_LEDGER_SRC_LEDGER_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/money/ledger/ledger.h"

enum { LEDGER_VALID = 0, LEDGER_US_PER_SECOND = 1000000 };

typedef struct ledger_request {
    const call_request *call;
    uint16_t command;
    uint8_t flags;
    uint32_t named;
    uint32_t subject;
    uint32_t replaces;
    int32_t night;
    int32_t counted_cents;
} ledger_request;

typedef struct ledger_texts {
    ev_bytes first;
    ev_bytes second;
} ledger_texts;

typedef struct ledger_settlement {
    int64_t difference;
    bool settles;
    bool sized;
} ledger_settlement;

__attribute__((warn_unused_result)) const money_ledger_shared_ledger *ledger_read_ledger(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *ledger_emit_money_ledger_entry_added(ev_out *out, const money_ledger_entry_added *event,
                                                                                        uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ledger_emit_money_ledger_entry_voided(ev_out *out, const money_ledger_entry_voided *event,
                                                                                         uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *ledger_emit_money_ledger_count_recorded(ev_out *out, const money_ledger_count_recorded *event,
                                                                                           uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool ledger_emit_money_ledger_rejected(ev_out *out, const money_ledger_rejected *event);
__attribute__((warn_unused_result)) bool ledger_emit_money_answered_cash_write(ev_out *out, const money_answered_cash_write *event);

void ledger_on_add(const ev_view *view, const ev_head *head, const money_ledger_add *event, ev_out *out);
void ledger_on_void(const ev_view *view, const ev_head *head, const money_ledger_void *event, ev_out *out);
void ledger_on_count(const ev_view *view, const ev_head *head, const money_ledger_count *event, ev_out *out);

__attribute__((warn_unused_result)) bool ledger_call_holds(const call_request *call);
__attribute__((warn_unused_result)) int64_t ledger_seconds(const ev_head *head);
__attribute__((warn_unused_result)) bool ledger_recorder_known(uint32_t person, int64_t seconds);
__attribute__((warn_unused_result)) bool ledger_night_recorded(int32_t night, int64_t seconds);
__attribute__((warn_unused_result)) bool ledger_printable(ev_bytes text);
__attribute__((warn_unused_result)) bool ledger_utf8(ev_bytes text);
__attribute__((warn_unused_result)) bool ledger_split(const ev_view *view, uint32_t first_bytes, uint32_t second_bytes, ledger_texts *texts);
__attribute__((warn_unused_result)) uint32_t ledger_text_free(const money_ledger_shared_ledger *book);
__attribute__((warn_unused_result)) uint32_t ledger_line_after(const money_ledger_shared_ledger *book, uint32_t entry);
__attribute__((warn_unused_result)) ledger_settlement ledger_settlement_of(const money_ledger_shared_ledger *book, int32_t counted_cents, uint8_t flags);

__attribute__((warn_unused_result)) bool ledger_refuse(ev_out *out, const ledger_request *request, uint8_t reason);
__attribute__((warn_unused_result)) bool ledger_answer(ev_out *out, const ledger_request *request, uint32_t subject);
__attribute__((warn_unused_result)) bool ledger_emit_entry(ev_out *out, const money_ledger_entry_added *entry, const ledger_texts *texts);

#endif
