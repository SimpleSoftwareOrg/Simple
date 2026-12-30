#ifndef SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_SRC_MONEY_LEDGER_SHARED_PART_H
#define SYSTEMS_MONEY_SHARED_MONEY_LEDGER_SHARED_SRC_MONEY_LEDGER_SHARED_PART_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/money/shared/money_ledger_shared/money_ledger_shared.h"

enum { LEDGER_SHARED_NO_INDEX = LEDGER_SHARED_LINES_CAP, LEDGER_SHARED_MICROSECONDS = 1000000 };

typedef money_ledger_shared_ledger ledger_part;

__attribute__((warn_unused_result)) uint32_t money_ledger_shared_clamp(uint32_t value, uint32_t cap);
void money_ledger_shared_count_rejected(ledger_part *ledger);
void money_ledger_shared_count_refused(ledger_part *ledger);
__attribute__((warn_unused_result)) int64_t money_ledger_shared_seconds(const ev_head *head);

__attribute__((warn_unused_result)) uint32_t money_ledger_shared_lines_used(const ledger_part *ledger);
__attribute__((warn_unused_result)) bool money_ledger_shared_line_is_count(uint16_t line);
__attribute__((warn_unused_result)) int32_t money_ledger_shared_line_night(const ledger_part *ledger, uint16_t line);
__attribute__((warn_unused_result)) uint32_t money_ledger_shared_line_index(const ledger_part *ledger, uint16_t line);
__attribute__((warn_unused_result)) uint32_t money_ledger_shared_last_count_index(const ledger_part *ledger);
void money_ledger_shared_order_insert(ledger_part *ledger, uint32_t position, uint16_t line);

__attribute__((warn_unused_result)) int64_t money_ledger_shared_signed_cents(const money_ledger_shared_record *record);
__attribute__((warn_unused_result)) uint32_t money_ledger_shared_void_index(const ledger_part *ledger, uint32_t entry);

__attribute__((warn_unused_result)) bool money_ledger_shared_text_put(ledger_part *ledger, money_ledger_shared_text *ref, ev_bytes counterparty, ev_bytes note);
__attribute__((warn_unused_result)) const money_ledger_shared_text *money_ledger_shared_text_of(const money_ledger_shared_text *table, uint32_t cap,
                                                                                                uint32_t number);
__attribute__((warn_unused_result)) core_str_t money_ledger_shared_text_note(const ledger_part *ledger, const money_ledger_shared_text *ref);

#endif
