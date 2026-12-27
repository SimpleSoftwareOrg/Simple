#ifndef LIB_RT_EVREHEARSE_TESTS_REHEARSE_SIGN_H
#define LIB_RT_EVREHEARSE_TESTS_REHEARSE_SIGN_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evrehearse/evrehearse.h"

enum {
    SIGN_OWN = EV_SCOPE_KINDS,
    SIGN_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    SHOP = 0,
    HALL = 1,
    SHOP_REPLY = SIGN_OWN + 1,
    SHOP_WAKE = SIGN_OWN + 2,
    SHOP_PAID = SIGN_OWN + 3,
    SHOP_ROW = SIGN_FOREIGN + 0,
    SHOP_VERDICT = SIGN_OWN + 4,
    SHOP_NEWS = SIGN_FOREIGN + 1,
    HALL_ROW = SIGN_OWN + 0,
    HALL_NEWS = SIGN_OWN + 1,
    HALL_VERDICT = SIGN_FOREIGN + 0,
    SIGN_FRESH_KINDS = 5
};

typedef enum {
    SIGN_OLD = 1,
    SIGN_NEW,
    SIGN_WRONG,
    SIGN_LATE,
    SIGN_MOVED,
    SIGN_WAKES,
    SIGN_NOT_TAKEN,
    SIGN_BROKEN,
    SIGN_ENDLESS,
    SIGN_NOTICE,
    SIGN_TWICE,
    SIGN_AGAIN,
    SIGN_DEAF,
    SIGN_PAYS,
    SIGN_FAR,
    SIGN_NO_WAKE,
    SIGN_BY_ROW,
    SIGN_BY_WAKE,
    SIGN_BY_NEXT_WAKE,
    SIGN_TELLS
} sign_text;

typedef struct sign_row {
    uint64_t text;
} sign_row;

typedef struct sign_verdict {
    uint64_t text;
    uint64_t taken;
} sign_verdict;

typedef struct sign_state {
    uint64_t text;
    uint64_t sent;
    uint64_t taken;
} sign_state;

extern const ev_application rehearse_sign_app;
extern const evrehearse_kind rehearse_sign_kinds[SIGN_FRESH_KINDS];

void rehearse_sign_set(sign_text text);

#endif
