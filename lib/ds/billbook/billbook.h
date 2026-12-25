#ifndef LIB_DS_BILLBOOK_BILLBOOK_H
#define LIB_DS_BILLBOOK_BILLBOOK_H

#include <stdint.h>

#include "lib/view/billsum/billsum.h"

enum {
    BILLBOOK_BILLS = 96,
    BILLBOOK_HEADS = 1024,
    BILLBOOK_DEVICES = 32,
    BILLBOOK_WINDOW = 64,
    BILLBOOK_ATTEMPTS = 99,
    BILLBOOK_UNCLEAR = 2,
    BILLBOOK_LAST_NUMBER = 21474835,
    BILLBOOK_UNDO_S = 120,
    BILLBOOK_QUIET_S = 43200,
    BILLBOOK_CLOCK_SLACK_S = 60
};

typedef enum billbook_kind {
    BILLBOOK_OPEN = 1,
    BILLBOOK_LINE,
    BILLBOOK_TAKE_BACK,
    BILLBOOK_TIP,
    BILLBOOK_PAY,
    BILLBOOK_CLOSED,
    BILLBOOK_TROUBLE,
    BILLBOOK_BOOKED,
    BILLBOOK_KINDS
} billbook_kind;

typedef enum billbook_moment { BILLBOOK_UNSET = 0, BILLBOOK_AT_FIRST_LINE, BILLBOOK_AT_PAYMENT, BILLBOOK_MOMENTS } billbook_moment;

typedef enum billbook_way { BILLBOOK_CARD = 1, BILLBOOK_CASH, BILLBOOK_NOTHING, BILLBOOK_WAYS } billbook_way;

typedef enum billbook_why { BILLBOOK_UNDONE = 0, BILLBOOK_WRONG_ENTRY, BILLBOOK_CHANGED_MIND, BILLBOOK_WHYS } billbook_why;

typedef enum billbook_problem { BILLBOOK_NOT_SENT = 1, BILLBOOK_REFUSED, BILLBOOK_UNKNOWN, BILLBOOK_PROBLEMS } billbook_problem;

typedef enum billbook_state {
    BILLBOOK_FILLING = 0,
    BILLBOOK_CLOSING,
    BILLBOOK_NOT_KNOWN,
    BILLBOOK_NO_NUMBER,
    BILLBOOK_DISPUTED,
    BILLBOOK_STATES
} billbook_state;

typedef enum billbook_answer {
    BILLBOOK_DONE = 0,
    BILLBOOK_REPEATED,
    BILLBOOK_SETTLED,
    BILLBOOK_IN_DISPUTE,
    BILLBOOK_SECOND_RECEIPT,
    BILLBOOK_BAD_KIND,
    BILLBOOK_BAD_TIME,
    BILLBOOK_BAD_PRESS,
    BILLBOOK_PRESS_OLD,
    BILLBOOK_DEVICES_FULL,
    BILLBOOK_BOOK_FULL,
    BILLBOOK_NO_BILL,
    BILLBOOK_GONE,
    BILLBOOK_LOCKED,
    BILLBOOK_BILL_FULL,
    BILLBOOK_BAD_LINE,
    BILLBOOK_TOO_MUCH,
    BILLBOOK_NO_LINE,
    BILLBOOK_BAD_PIECES,
    BILLBOOK_NEEDS_REASON,
    BILLBOOK_BAD_TIP,
    BILLBOOK_BAD_WAY,
    BILLBOOK_MOMENT_UNSET,
    BILLBOOK_STOPPED,
    BILLBOOK_TWO_UNCLEAR,
    BILLBOOK_VERSION_OLD,
    BILLBOOK_NOTHING_TO_PAY,
    BILLBOOK_SUM_DIFFERS,
    BILLBOOK_BAD_GIVEN,
    BILLBOOK_NO_ATTEMPT_LEFT,
    BILLBOOK_BAD_ATTEMPT,
    BILLBOOK_NO_PRINT_TIME,
    BILLBOOK_PRINTED_BEFORE,
    BILLBOOK_BAD_PROBLEM,
    BILLBOOK_NOT_PRINTED,
    BILLBOOK_ANSWERS
} billbook_answer;

typedef struct billbook_step {
    int64_t time_s;
    int64_t cents;
    int64_t given_cents;
    int64_t printed_s;
    billsum_line line;
    uint32_t device;
    uint32_t press;
    uint32_t person;
    uint32_t bill;
    uint32_t product;
    uint32_t version;
    uint32_t receipt;
    uint32_t fiscal_device;
    uint16_t attempt;
    uint16_t line_index;
    uint16_t pieces;
    uint8_t kind;
    uint8_t choice;
} billbook_step;

typedef struct billbook_result {
    billbook_answer answer;
    uint32_t bill;
    uint32_t line_index;
} billbook_result;

typedef struct billbook_line {
    int64_t added_s;
    int64_t taken_s;
    billsum_line sold;
    uint32_t product;
    uint32_t added_by;
    uint32_t taken_by;
    uint16_t taken;
    uint8_t why;
    uint8_t unseen;
} billbook_line;

typedef struct billbook_bill {
    int64_t tip_cents;
    int64_t due_cents;
    int64_t given_cents;
    int64_t opened_s;
    int64_t paid_s;
    int64_t printed_s;
    uint32_t number;
    uint32_t version;
    uint32_t opened_by;
    uint32_t paid_by;
    uint32_t receipt;
    uint32_t fiscal_device;
    uint32_t second_receipt;
    uint16_t attempt;
    uint16_t lines;
    uint8_t state;
    uint8_t way;
    uint8_t reserved[6];
    billbook_line line[BILLSUM_LINES];
} billbook_bill;

typedef struct billbook_head {
    int64_t turnover_cents;
    int64_t tip_cents;
    int64_t printed_s;
    uint32_t number;
    uint32_t paid_by;
    uint32_t receipt;
    uint32_t fiscal_device;
    uint32_t second_receipt;
    uint16_t attempt;
    uint8_t way;
    uint8_t reserved;
} billbook_head;

typedef struct billbook_device {
    uint64_t seen;
    int64_t last_s;
    uint32_t device;
    uint32_t highest;
} billbook_device;

typedef struct billbook_sums {
    int64_t turnover_cents;
    int64_t discount_cents;
    int64_t paid_cents[BILLBOOK_WAYS];
    int64_t tip_cents[BILLBOOK_WAYS];
    uint32_t pieces[BILLSUM_REASONS];
    uint32_t printed;
    uint32_t booked;
    uint32_t without_payment;
    uint32_t second_receipts;
} billbook_sums;

typedef struct billbook {
    billbook_bill bills[BILLBOOK_BILLS];
    billbook_head heads[BILLBOOK_HEADS];
    billbook_device devices[BILLBOOK_DEVICES];
    billbook_sums sums;
    uint32_t head_count;
    uint32_t last_number;
    uint32_t stopped_by;
    uint32_t moment;
} billbook;

_Static_assert(sizeof(billbook_line) == 40, "a line is 40 bytes");
_Static_assert(sizeof(billbook_bill) == 2648, "a bill is 2,648 bytes");
_Static_assert(sizeof(billbook_head) == 48, "a head is 48 bytes");

billbook_result billbook_apply(billbook *book, const billbook_step *step);
const billbook_bill *billbook_find(const billbook *book, uint32_t number);
const billbook_head *billbook_printed(const billbook *book, uint32_t number);
billsum_total billbook_total(const billbook_bill *bill);
uint16_t billbook_pieces_left(const billbook_line *line);
uint32_t billbook_unclear(const billbook *book);
uint32_t billbook_reference(uint32_t number, uint16_t attempt);

#endif
