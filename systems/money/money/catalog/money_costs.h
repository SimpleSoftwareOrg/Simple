#ifndef SYSTEMS_MONEY_MONEY_CATALOG_MONEY_COSTS_H
#define SYSTEMS_MONEY_MONEY_CATALOG_MONEY_COSTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    MONEY_COSTS_ID_BYTES = 16,
    MONEY_COSTS_WEEKDAYS = 7,
    MONEY_COSTS_WEEKDAYS_ALL = 127,
    MONEY_COSTS_NAME_MAX = 48,
    MONEY_COSTS_REASON_MAX = 200,
    MONEY_COSTS_ROWS_MAX = 62,
    MONEY_COSTS_LINE_MAX = 65535,
    MONEY_COSTS_FACT_MAX = 2147483647,
    MONEY_COSTS_CENTS_MAX = 1000000000,
    MONEY_COSTS_NUMBER_MAX = 1000000,
    MONEY_COSTS_VAT_MAX = 10000,
    MONEY_COSTS_QUARTERS = 4,
    MONEY_COSTS_INCOME_BAR = 1,
    MONEY_COSTS_INCOME_DOOR = 2,
    MONEY_COSTS_INCOME_OTHER = 4,
    MONEY_COSTS_INCOME_ALL = 7
};

enum {
    MONEY_COSTS_PER_PERSON_NIGHT = 1,
    MONEY_COSTS_PER_PERSON_EVENT = 2,
    MONEY_COSTS_PER_HOUR = 3,
    MONEY_COSTS_PER_NIGHT = 4,
    MONEY_COSTS_PER_MONTH = 5,
    MONEY_COSTS_SHARE_OF_DOOR = 6
};
enum { MONEY_COSTS_IS_COST = 1, MONEY_COSTS_IS_SET_ASIDE = 2, MONEY_COSTS_IS_INVESTMENT = 3, MONEY_COSTS_IS_ONCE = 4 };
enum { MONEY_COSTS_POSITION_IS_SET = 1, MONEY_COSTS_POSITION_IS_ENDED = 2 };
enum { MONEY_COSTS_RATE_IS_SET = 1, MONEY_COSTS_RATE_IS_WITHDRAWN = 2, MONEY_COSTS_RATE_IS_ENDED = 3 };
enum { MONEY_COSTS_INCOME_VAT_IS_SET = 1, MONEY_COSTS_INCOME_VAT_IS_WITHDRAWN = 2 };
enum { MONEY_COSTS_PERSON_IS_COVERED = 1, MONEY_COSTS_PERSON_COUNTS_AGAIN = 2 };
enum { MONEY_COSTS_USUAL_IS_SET = 1, MONEY_COSTS_USUAL_IS_WITHDRAWN = 2 };
enum { MONEY_COSTS_ENTRY_ESTIMATED = 1, MONEY_COSTS_ENTRY_REAL = 2, MONEY_COSTS_ENTRY_TAKEN_BACK = 3 };
enum { MONEY_COSTS_PAID_UNSAID = 0, MONEY_COSTS_PAID_CASH = 1, MONEY_COSTS_PAID_BANK = 2 };

enum {
    MONEY_COSTS_ROW_BYTES = 32,
    MONEY_COSTS_LINE_ADDED_BYTES = 16,
    MONEY_COSTS_LINE_RENAMED_BYTES = 16,
    MONEY_COSTS_POSITION_SET_BYTES = 20,
    MONEY_COSTS_RATE_SET_BYTES = 104,
    MONEY_COSTS_USUAL_SET_BYTES = 48,
    MONEY_COSTS_ENTRY_SET_BYTES = 56,
    MONEY_COSTS_BILL_SET_BYTES = 232,
    MONEY_COSTS_BILL_WITHDRAWN_BYTES = 24,
    MONEY_COSTS_INCOME_VAT_SET_BYTES = 24,
    MONEY_COSTS_PERSON_SET_BYTES = 28
};

typedef struct money_costs_bill_row {
    int32_t day;
    uint8_t part;
    uint8_t reserved[3];
    uint8_t event[MONEY_COSTS_ID_BYTES];
    int64_t cents;
} money_costs_bill_row;

typedef struct money_costs_line_added {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    uint8_t how;
    uint8_t result;
    uint16_t name_bytes;
} money_costs_line_added;

typedef struct money_costs_line_renamed {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    uint16_t name_bytes;
    uint8_t reserved[2];
} money_costs_line_renamed;

typedef struct money_costs_position_set {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    int32_t since_day;
    uint8_t position;
    uint8_t state;
    uint8_t reserved[2];
} money_costs_position_set;

typedef struct money_costs_rate_set {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    int32_t since_day;
    uint32_t replaces;
    uint16_t vat;
    uint16_t reason_bytes;
    uint8_t series[MONEY_COSTS_ID_BYTES];
    uint8_t amount_days;
    uint8_t none_days;
    uint8_t state;
    uint8_t paid;
    uint8_t estimated;
    uint8_t reserved[3];
    int64_t amounts[MONEY_COSTS_WEEKDAYS];
} money_costs_rate_set;

typedef struct money_costs_usual_set {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    int32_t since_day;
    uint32_t number;
    uint32_t replaces;
    uint8_t series[MONEY_COSTS_ID_BYTES];
    uint8_t state;
    uint8_t days;
    uint8_t reserved[6];
} money_costs_usual_set;

typedef struct money_costs_entry_set {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    int32_t day;
    uint32_t replaces;
    uint32_t number;
    int64_t amount_cents;
    uint8_t event[MONEY_COSTS_ID_BYTES];
    uint16_t vat;
    uint16_t reason_bytes;
    uint8_t part;
    uint8_t state;
    uint8_t has_number;
    uint8_t paid;
} money_costs_entry_set;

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

typedef struct money_costs_bill_withdrawn {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    uint32_t bill;
    uint16_t reason_bytes;
    uint8_t reserved[6];
} money_costs_bill_withdrawn;

typedef struct money_costs_income_vat_set {
    uint32_t fact;
    uint32_t person;
    int32_t since_day;
    uint32_t replaces;
    uint16_t bar_vat;
    uint16_t door_vat;
    uint16_t other_vat;
    uint8_t state;
    uint8_t said;
} money_costs_income_vat_set;

typedef struct money_costs_person_set {
    uint32_t fact;
    uint32_t line;
    uint32_t person;
    int32_t since_day;
    uint32_t whom;
    uint32_t replaces;
    uint8_t state;
    uint8_t reserved[3];
} money_costs_person_set;

_Static_assert(sizeof(money_costs_bill_row) == MONEY_COSTS_ROW_BYTES, "a row of a bill is 32 bytes");
_Static_assert(offsetof(money_costs_bill_row, event) == 8, "money_costs_bill_row.event is at 8");
_Static_assert(offsetof(money_costs_bill_row, cents) == 24, "money_costs_bill_row.cents is at 24");
_Static_assert(sizeof(money_costs_line_added) == MONEY_COSTS_LINE_ADDED_BYTES, "money.costs_line_added is 16 bytes");
_Static_assert(offsetof(money_costs_line_added, name_bytes) == 14, "money_costs_line_added.name_bytes is at 14");
_Static_assert(sizeof(money_costs_line_renamed) == MONEY_COSTS_LINE_RENAMED_BYTES, "money.costs_line_renamed is 16 bytes");
_Static_assert(offsetof(money_costs_line_renamed, name_bytes) == 12, "money_costs_line_renamed.name_bytes is at 12");
_Static_assert(sizeof(money_costs_position_set) == MONEY_COSTS_POSITION_SET_BYTES, "money.costs_position_set is 20 bytes");
_Static_assert(offsetof(money_costs_position_set, state) == 17, "money_costs_position_set.state is at 17");
_Static_assert(sizeof(money_costs_rate_set) == MONEY_COSTS_RATE_SET_BYTES, "money.costs_rate_set is 104 bytes");
_Static_assert(offsetof(money_costs_rate_set, series) == 24, "money_costs_rate_set.series is at 24");
_Static_assert(offsetof(money_costs_rate_set, amounts) == 48, "money_costs_rate_set.amounts is at 48");
_Static_assert(sizeof(money_costs_usual_set) == MONEY_COSTS_USUAL_SET_BYTES, "money.costs_usual_set is 48 bytes");
_Static_assert(offsetof(money_costs_usual_set, series) == 24, "money_costs_usual_set.series is at 24");
_Static_assert(offsetof(money_costs_usual_set, state) == 40, "money_costs_usual_set.state is at 40");
_Static_assert(sizeof(money_costs_entry_set) == MONEY_COSTS_ENTRY_SET_BYTES, "money.costs_entry_set is 56 bytes");
_Static_assert(offsetof(money_costs_entry_set, amount_cents) == 24, "money_costs_entry_set.amount_cents is at 24");
_Static_assert(offsetof(money_costs_entry_set, event) == 32, "money_costs_entry_set.event is at 32");
_Static_assert(offsetof(money_costs_entry_set, paid) == 55, "money_costs_entry_set.paid is at 55");
_Static_assert(sizeof(money_costs_bill_set) == MONEY_COSTS_BILL_SET_BYTES, "money.costs_bill_set is 232 bytes");
_Static_assert(offsetof(money_costs_bill_set, net_cents) == 16, "money_costs_bill_set.net_cents is at 16");
_Static_assert(offsetof(money_costs_bill_set, reason) == 32, "money_costs_bill_set.reason is at 32");
_Static_assert(sizeof(money_costs_bill_withdrawn) == MONEY_COSTS_BILL_WITHDRAWN_BYTES, "money.costs_bill_withdrawn is 24 bytes");
_Static_assert(offsetof(money_costs_bill_withdrawn, reason_bytes) == 16, "money_costs_bill_withdrawn.reason_bytes is at 16");
_Static_assert(sizeof(money_costs_income_vat_set) == MONEY_COSTS_INCOME_VAT_SET_BYTES, "money.costs_income_vat_set is 24 bytes");
_Static_assert(offsetof(money_costs_income_vat_set, bar_vat) == 16, "money_costs_income_vat_set.bar_vat is at 16");
_Static_assert(offsetof(money_costs_income_vat_set, state) == 22, "money_costs_income_vat_set.state is at 22");

_Static_assert(sizeof(money_costs_person_set) == MONEY_COSTS_PERSON_SET_BYTES, "money.costs_person_set is 28 bytes");
_Static_assert(offsetof(money_costs_person_set, whom) == 16, "money_costs_person_set.whom is at 16");
_Static_assert(offsetof(money_costs_person_set, state) == 24, "money_costs_person_set.state is at 24");

extern const ev_entry money_costs_line_added_entry;
extern const ev_entry money_costs_line_renamed_entry;
extern const ev_entry money_costs_position_set_entry;
extern const ev_entry money_costs_rate_set_entry;
extern const ev_entry money_costs_usual_set_entry;
extern const ev_entry money_costs_entry_set_entry;
extern const ev_entry money_costs_bill_set_entry;
extern const ev_entry money_costs_bill_withdrawn_entry;
extern const ev_entry money_costs_income_vat_set_entry;
extern const ev_entry money_costs_person_set_entry;

#endif
