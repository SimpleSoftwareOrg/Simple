#ifndef SYSTEMS_MONEY_MONEY_COSTS_RULES_COSTS_RULES_H
#define SYSTEMS_MONEY_MONEY_COSTS_RULES_COSTS_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/catalog/money_costs.h"

enum {
    COSTS_LINES_CAP = 48,
    COSTS_LINE_STARTS = COSTS_LINES_CAP + 2,
    COSTS_POSITIONS_CAP = 512,
    COSTS_RATES_CAP = 512,
    COSTS_USUAL_CAP = 512,
    COSTS_ENTRIES_CAP = 8192,
    COSTS_BILLS_CAP = 1024,
    COSTS_INCOME_CAP = 64,
    COSTS_PERSONS_CAP = 64,
    COSTS_SALARIED_CAP = 64,
    COSTS_DAYS_CAP = 480,
    MONEY_COSTS_DAYS_FIRST = 18262,
    MONEY_COSTS_DAYS_MAX_OFFSET = 32767
};

enum { MONEY_COSTS_ROW_BYTES = 32, MONEY_COSTS_BILL_SET_BYTES = 232 };
enum { COSTS_FROM_NOTHING = 0, COSTS_FROM_BILL, COSTS_FROM_ENTRY, COSTS_FROM_SHIFTS, COSTS_FROM_USUAL, COSTS_FROM_RATE, COSTS_FROM_UNKNOWN };
enum { COSTS_WHY_NONE = 0, COSTS_WHY_NOT_KNOWN, COSTS_WHY_NO_RATE, COSTS_WHY_TWO_RATES };
enum { COSTS_FLAG_GONE = 1, COSTS_FLAG_AFTER_END = 2, COSTS_FLAG_PAY_DIFFERS = 4, COSTS_FLAG_CREDIT_LOOSE = 8 };
enum { COSTS_RATE_SILENT = 0, COSTS_RATE_AMOUNT, COSTS_RATE_NONE, COSTS_RATE_END };
enum { COSTS_SHARES_DONE = 0, COSTS_SHARES_UNKNOWN_WEIGHT, COSTS_SHARES_BAD };
enum {
    COSTS_ENTRY_STANDS = 0, COSTS_ENTRY_NOT_NUMBERED, COSTS_ENTRY_NO_LINE, COSTS_ENTRY_BAD_FIGURES, COSTS_ENTRY_BAD_DAY,
    COSTS_ENTRY_EVENT_MISSING, COSTS_ENTRY_EVENT_UNWANTED, COSTS_ENTRY_NOT_MONTH_START, COSTS_ENTRY_BACK_WITH_FIGURES,
    COSTS_ENTRY_NOT_LIVING, COSTS_ENTRY_BACK_ELSEWHERE, COSTS_ENTRY_PLACE_TAKEN, COSTS_ENTRY_BILLED, COSTS_ENTRY_FULL
};

typedef struct money_costs_bill_row {
    int32_t day;
    uint8_t part;
    uint8_t reserved[3];
    uint8_t event[MONEY_COSTS_ID_BYTES];
    int64_t cents;
} money_costs_bill_row;

typedef struct money_costs_bill_set {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    uint32_t invoice;
    int64_t net_cents;
    uint16_t count;
    uint16_t reason_bytes;
    uint32_t credits;
    char reason[MONEY_COSTS_REASON_MAX];
} money_costs_bill_set;

_Static_assert(sizeof(money_costs_bill_row) == MONEY_COSTS_ROW_BYTES, "a row of a bill is 32 bytes");
_Static_assert(offsetof(money_costs_bill_row, event) == 8, "money_costs_bill_row.event is at 8");
_Static_assert(offsetof(money_costs_bill_row, cents) == 24, "money_costs_bill_row.cents is at 24");
_Static_assert(sizeof(money_costs_bill_set) == MONEY_COSTS_BILL_SET_BYTES, "money.costs_bill_set is 232 bytes");
_Static_assert(offsetof(money_costs_bill_set, net_cents) == 16, "money_costs_bill_set.net_cents is at 16");
_Static_assert(offsetof(money_costs_bill_set, reason) == 32, "money_costs_bill_set.reason is at 32");

typedef struct costs_line {
    uint32_t fact;
    int32_t added_day;
    uint8_t how;
    uint8_t result;
    uint16_t name_bytes;
    char name[MONEY_COSTS_NAME_MAX];
} costs_line;

typedef struct costs_position {
    uint32_t fact;
    uint32_t line;
    int32_t since_day;
    uint8_t position;
    uint8_t state;
    uint8_t reserved[2];
} costs_position;

typedef struct costs_rate {
    money_costs_rate_set said;
    char reason[MONEY_COSTS_REASON_MAX];
} costs_rate;

typedef struct costs_entry {
    money_costs_entry_set said;
    char reason[MONEY_COSTS_REASON_MAX];
} costs_entry;

typedef struct costs_bill {
    money_costs_bill_set said;
    uint32_t withdrawn_by;
    uint32_t reserved;
    money_costs_bill_row rows[MONEY_COSTS_ROWS_MAX];
} costs_bill;

typedef struct costs_book {
    uint32_t last_fact;
    uint32_t n_lines;
    uint32_t n_positions;
    uint32_t n_rates;
    uint32_t n_usual;
    uint32_t n_entries;
    uint32_t n_bills;
    uint32_t n_income;
    uint32_t n_refused;
    uint32_t n_salaried;
    uint32_t n_days;
    costs_line line[COSTS_LINES_CAP];
    costs_position position[COSTS_POSITIONS_CAP];
    costs_rate rate[COSTS_RATES_CAP];
    money_costs_usual_set usual[COSTS_USUAL_CAP];
    costs_entry entry[COSTS_ENTRIES_CAP];
    costs_bill bill[COSTS_BILLS_CAP];
    money_costs_income_vat_set income[COSTS_INCOME_CAP];
    money_costs_person_set salaried[COSTS_SALARIED_CAP];
    uint16_t days[COSTS_DAYS_CAP];
} costs_book;

typedef struct costs_event {
    uint8_t event[MONEY_COSTS_ID_BYTES];
    uint8_t series[MONEY_COSTS_ID_BYTES];
} costs_event;

typedef struct costs_shift {
    uint8_t event[MONEY_COSTS_ID_BYTES];
    int64_t pay_cents;
    uint32_t person;
    uint32_t quarters;
    uint8_t position;
    bool has_pay;
} costs_shift;

typedef struct costs_picked {
    uint32_t entry_from[COSTS_LINE_STARTS];
    uint32_t bill_from[COSTS_LINE_STARTS];
    uint16_t entry[COSTS_ENTRIES_CAP];
    uint16_t bill[COSTS_BILLS_CAP];
    uint8_t skipped[COSTS_ENTRIES_CAP];
    uint8_t wanted[COSTS_BILLS_CAP];
} costs_picked;

typedef struct costs_income {
    uint16_t bar_vat;
    uint16_t door_vat;
    uint16_t other_vat;
    uint8_t said;
} costs_income;

typedef struct costs_around {
    const costs_event *events;
    const costs_shift *shifts;
    uint32_t n_events;
    uint32_t n_shifts;
    int64_t door_net_cents;
    bool door_known;
    bool gone;
    const costs_picked *picked;
} costs_around;

typedef struct costs_place {
    uint32_t line;
    int32_t day;
    uint8_t event[MONEY_COSTS_ID_BYTES];
    uint8_t part;
} costs_place;

typedef struct costs_source {
    int64_t cents;
    int64_t vat_cents;
    uint64_t number;
    uint32_t fact;
    uint8_t from;
    uint8_t why;
    uint8_t flags;
    bool estimated;
    bool counted;
} costs_source;

typedef struct costs_when {
    uint8_t series[MONEY_COSTS_ID_BYTES];
    int32_t day;
    uint8_t weekday;
} costs_when;

typedef struct costs_rate_answer {
    int64_t amount;
    int32_t since_day;
    uint32_t fact;
    uint16_t vat;
    uint8_t kind;
    bool estimated;
} costs_rate_answer;

typedef struct costs_usual_answer {
    uint32_t number;
    bool said;
} costs_usual_answer;

typedef struct costs_weight {
    int64_t cents;
    bool known;
} costs_weight;

__attribute__((warn_unused_result)) uint8_t costs_weekday(int32_t day);
__attribute__((warn_unused_result)) costs_rate_answer costs_rate_for(const costs_book *book, uint32_t line, const costs_when *when);
__attribute__((warn_unused_result)) bool costs_rate_reaches(const costs_book *book, uint32_t line, const costs_when *when);
__attribute__((warn_unused_result)) bool costs_line_ended(const costs_book *book, uint32_t line, int32_t day);
__attribute__((warn_unused_result)) int32_t costs_rate_later_than(const costs_book *book, uint32_t line, const uint8_t series[MONEY_COSTS_ID_BYTES],
                                                                  int32_t day);
__attribute__((warn_unused_result)) bool costs_comes_once(const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) bool costs_below_result(const costs_line *line);
__attribute__((warn_unused_result)) bool costs_position_holds(const costs_book *book, uint32_t line, uint8_t position, int32_t day);
__attribute__((warn_unused_result)) costs_income costs_income_vat(const costs_book *book, int32_t day);
__attribute__((warn_unused_result)) bool costs_person_salaried(const costs_book *book, uint32_t whom, int32_t day);
__attribute__((warn_unused_result)) bool costs_person_salaried_after(const costs_book *book, const money_costs_person_set *next, int32_t day);
__attribute__((warn_unused_result)) bool costs_person_stands(const costs_book *book, const money_costs_person_set *said);
__attribute__((warn_unused_result)) uint8_t costs_day_said(const costs_book *book, int32_t day);
void costs_pick(const costs_book *book, int32_t first_day, int32_t last_day, costs_picked *picked);
__attribute__((warn_unused_result)) const money_costs_bill_row *costs_billed_in(const costs_book *book, const costs_picked *picked, const costs_place *place,
                                                                                uint32_t *fact);
__attribute__((warn_unused_result)) const costs_entry *costs_entered_in(const costs_book *book, const costs_picked *picked, const costs_place *place);
__attribute__((warn_unused_result)) bool costs_other_part_in(const costs_book *book, const costs_picked *picked, const costs_place *place);
__attribute__((warn_unused_result)) bool costs_credit_loose(const costs_book *book, uint32_t fact);
__attribute__((warn_unused_result)) bool costs_line_has_position(const costs_book *book, uint32_t line, int32_t day);
__attribute__((warn_unused_result)) uint32_t costs_position_owner(const costs_book *book, uint8_t position, int32_t day);
__attribute__((warn_unused_result)) uint32_t costs_position_taken(const costs_book *book, uint32_t line, uint8_t position, int32_t since_day);
__attribute__((warn_unused_result)) bool costs_usual_for(const costs_book *book, uint32_t line, const costs_when *when, uint32_t *number);

__attribute__((warn_unused_result)) costs_rate_answer costs_rate_with(const costs_book *book, const money_costs_rate_set *extra, uint32_t line,
                                                                      const costs_when *when);
__attribute__((warn_unused_result)) costs_rate_answer costs_rate_own(const costs_book *book, uint32_t line, const costs_when *when);
__attribute__((warn_unused_result)) bool costs_rate_stands(const costs_book *book, const money_costs_rate_set *rate);
__attribute__((warn_unused_result)) costs_usual_answer costs_usual_with(const costs_book *book, const money_costs_usual_set *extra, uint32_t line,
                                                                        const costs_when *when);
__attribute__((warn_unused_result)) bool costs_usual_own(const costs_book *book, uint32_t line, const costs_when *when, uint32_t *number);
__attribute__((warn_unused_result)) bool costs_usual_stands(const costs_book *book, const money_costs_usual_set *usual);
__attribute__((warn_unused_result)) costs_income costs_income_with(const costs_book *book, const money_costs_income_vat_set *extra, int32_t day);
__attribute__((warn_unused_result)) bool costs_income_stands(const costs_book *book, const money_costs_income_vat_set *said, uint8_t which);

__attribute__((warn_unused_result)) bool costs_same_id(const uint8_t left[MONEY_COSTS_ID_BYTES], const uint8_t right[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) bool costs_no_id(const uint8_t identity[MONEY_COSTS_ID_BYTES]);
__attribute__((warn_unused_result)) const money_costs_bill_row *costs_billed(const costs_book *book, const costs_place *place, uint32_t *fact);
__attribute__((warn_unused_result)) const costs_entry *costs_entered(const costs_book *book, const costs_place *place);

__attribute__((warn_unused_result)) uint8_t costs_entry_refused(const costs_book *book, const money_costs_entry_set *said);
__attribute__((warn_unused_result)) uint32_t costs_entry_last(const costs_book *book);
__attribute__((warn_unused_result)) uint32_t costs_entry_newest(const costs_book *book, uint32_t line);
__attribute__((warn_unused_result)) const costs_entry *costs_entry_living(const costs_book *book, uint32_t line, uint32_t fact);
__attribute__((warn_unused_result)) uint32_t costs_entry_holder(const costs_book *book, const costs_place *place);
__attribute__((warn_unused_result)) costs_source costs_entry_source(const money_costs_entry_set *said);

__attribute__((warn_unused_result)) bool costs_other_part(const costs_book *book, const costs_place *place);
__attribute__((warn_unused_result)) bool costs_month_start(int32_t day);
__attribute__((warn_unused_result)) costs_source costs_source_of(const costs_book *book, const costs_place *place, const costs_around *around);

__attribute__((warn_unused_result)) uint8_t costs_shares(int64_t net_cents, const costs_weight *weights, uint32_t count, int64_t *shares);
__attribute__((warn_unused_result)) uint32_t costs_bill_twice(const money_costs_bill_row *rows, uint32_t count);
__attribute__((warn_unused_result)) uint32_t costs_bill_covered(const costs_book *book, uint32_t line, const money_costs_bill_row *rows, uint32_t count);
__attribute__((warn_unused_result)) bool costs_bill_has_invoice(const costs_book *book, uint32_t line, uint32_t invoice);
__attribute__((warn_unused_result)) int64_t costs_invoice_billed(const costs_book *book, uint32_t invoice);
__attribute__((warn_unused_result)) bool costs_invoice_holds(const costs_book *book, uint32_t invoice, int64_t invoice_net, int64_t net);

#endif
