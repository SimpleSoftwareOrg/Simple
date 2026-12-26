#ifndef SYSTEMS_DEMO_SHOP_TILL_CATALOG_TILL_CATALOG_H
#define SYSTEMS_DEMO_SHOP_TILL_CATALOG_TILL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    TILL_SCOPE = 1,
    TILL_ASK = TILL_SCOPE * EV_SCOPE_KINDS + 0,
    TILL_ANSWER = TILL_SCOPE * EV_SCOPE_KINDS + 1,
    TILL_ORDER_OPENED = TILL_SCOPE * EV_SCOPE_KINDS + 2,
    TILL_LINE_ADDED = TILL_SCOPE * EV_SCOPE_KINDS + 3,
    TILL_LINE_REMOVED = TILL_SCOPE * EV_SCOPE_KINDS + 4,
    TILL_PAYMENT_OPENED = TILL_SCOPE * EV_SCOPE_KINDS + 5,
    TILL_PAYMENT_UNCLEAR = TILL_SCOPE * EV_SCOPE_KINDS + 6,
    TILL_PAYMENT_ENDED = TILL_SCOPE * EV_SCOPE_KINDS + 7,
    TILL_MONEY_BACK = TILL_SCOPE * EV_SCOPE_KINDS + 8,
    TILL_ORDER_CLOSED = TILL_SCOPE * EV_SCOPE_KINDS + 9,
    TILL_CLOCK_TICK = TILL_SCOPE * EV_SCOPE_KINDS + 10,
    TILL_OUTCALL_WANT = TILL_SCOPE * EV_SCOPE_KINDS + 11,
    TILL_OUTCALL_GO = TILL_SCOPE * EV_SCOPE_KINDS + 12,
    TILL_OUTCALL_RESULT = TILL_SCOPE * EV_SCOPE_KINDS + 13,
    TILL_OUTCALL_DONE = TILL_SCOPE * EV_SCOPE_KINDS + 14,
    TILL_OUTCALL_REQUEST = TILL_SCOPE * EV_SCOPE_KINDS + 15,
    TILL_OUTCALL_ANSWERED = TILL_SCOPE * EV_SCOPE_KINDS + 16,
    TILL_IO_BLOB_STORED = TILL_SCOPE * EV_SCOPE_KINDS + 17,
    TILL_CLOCK_WAKE = TILL_SCOPE * EV_SCOPE_KINDS + 18
};

enum {
    TILL_GOODS = 12,
    TILL_CENTS_MAX = 1000000,
    TILL_SERVICE_PAY = 1,
    TILL_OPERATION_PAY = 1,
    TILL_OPERATION_ASK = 2
};

enum {
    TILL_ACT_OPEN = 1,
    TILL_ACT_ADD = 2,
    TILL_ACT_REMOVE = 3,
    TILL_ACT_PAY = 4,
    TILL_ACT_BACK = 5,
    TILL_ACT_CLOSE = 6
};

enum {
    TILL_OUTCOME_DONE = 1,
    TILL_OUTCOME_BAD_ASK = 2,
    TILL_OUTCOME_SHOP_FULL = 3,
    TILL_OUTCOME_NO_ORDER = 4,
    TILL_OUTCOME_CLOSED = 5,
    TILL_OUTCOME_LINES_FULL = 6,
    TILL_OUTCOME_NO_LINE = 7,
    TILL_OUTCOME_BELOW_HELD = 8,
    TILL_OUTCOME_TOO_MUCH = 9,
    TILL_OUTCOME_PAYMENTS_FULL = 10,
    TILL_OUTCOME_NO_PAYMENT = 11,
    TILL_OUTCOME_NOT_PAID = 12,
    TILL_OUTCOME_BACK_ALREADY = 13,
    TILL_OUTCOME_PAYMENT_OPEN = 14,
    TILL_OUTCOME_NO_NUMBERS = 15
};

enum {
    TILL_PAYMENT_STATE_OPEN = 1,
    TILL_PAYMENT_STATE_PAID = 2,
    TILL_PAYMENT_STATE_REFUSED = 3,
    TILL_PAYMENT_STATE_UNKNOWN = 4,
    TILL_PAYMENT_STATE_BACK = 5
};

enum { TILL_WHY_SERVICE = 1, TILL_WHY_NOT_SENT = 2, TILL_WHY_TIME = 3 };

typedef struct till_ask {
    uint32_t request;
    uint32_t order;
    uint32_t line;
    uint32_t payment;
    uint32_t cents;
    uint16_t act;
    uint16_t good;
} till_ask;

typedef struct till_answer {
    uint32_t request;
    uint32_t order;
    uint32_t line;
    uint32_t payment;
    uint32_t price_cents;
    uint32_t held_cents;
    uint16_t act;
    uint16_t outcome;
    uint32_t reserved;
} till_answer;

typedef struct till_order_opened {
    uint32_t order;
    uint32_t forgets;
} till_order_opened;

typedef struct till_line_added {
    uint32_t order;
    uint32_t line;
    uint16_t good;
    uint8_t reserved[6];
} till_line_added;

typedef struct till_line_removed {
    uint32_t order;
    uint32_t line;
} till_line_removed;

typedef struct till_payment_opened {
    uint32_t payment;
    uint32_t order;
    uint32_t cents;
    uint32_t reserved;
} till_payment_opened;

typedef struct till_payment_unclear {
    uint32_t payment;
    uint16_t outcome;
    uint16_t reserved;
} till_payment_unclear;

typedef struct till_payment_ended {
    uint32_t payment;
    uint32_t order;
    uint32_t cents;
    uint16_t result;
    uint16_t why;
} till_payment_ended;

typedef struct till_money_back {
    uint32_t payment;
    uint32_t order;
    uint32_t cents;
    uint32_t reserved;
} till_money_back;

typedef struct till_order_closed {
    uint32_t order;
    uint32_t reserved;
} till_order_closed;

_Static_assert(sizeof(till_ask) == 24, "till.ask is 24 bytes");
_Static_assert(sizeof(till_answer) == 32, "till.answer is 32 bytes");
_Static_assert(sizeof(till_order_opened) == 8, "till.order_opened is 8 bytes");
_Static_assert(sizeof(till_line_added) == 16, "till.line_added is 16 bytes");
_Static_assert(sizeof(till_line_removed) == 8, "till.line_removed is 8 bytes");
_Static_assert(sizeof(till_payment_opened) == 16, "till.payment_opened is 16 bytes");
_Static_assert(sizeof(till_payment_unclear) == 8, "till.payment_unclear is 8 bytes");
_Static_assert(sizeof(till_payment_ended) == 16, "till.payment_ended is 16 bytes");
_Static_assert(sizeof(till_money_back) == 16, "till.money_back is 16 bytes");
_Static_assert(sizeof(till_order_closed) == 8, "till.order_closed is 8 bytes");

extern const ev_entry till_ask_entry;
extern const ev_entry till_answer_entry;
extern const ev_entry till_order_opened_entry;
extern const ev_entry till_line_added_entry;
extern const ev_entry till_line_removed_entry;
extern const ev_entry till_payment_opened_entry;
extern const ev_entry till_payment_unclear_entry;
extern const ev_entry till_payment_ended_entry;
extern const ev_entry till_money_back_entry;
extern const ev_entry till_order_closed_entry;
extern const ev_catalog till_catalog;

#endif
