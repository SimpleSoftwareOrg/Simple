#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_ABSENT_ICASH_ABSENT_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_ABSENT_ICASH_ABSENT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    ICASH_ABSENT_CAP = 16,
    ICASH_ABSENT_ANSWERS = 3,
    ICASH_ABSENT_SPAN_S = 7200,
    ICASH_ABSENT_PUTS = 5,
    ICASH_ABSENT_GIVEN_UP = ICASH_ABSENT_PUTS + 1
};

typedef struct icash_absent_row {
    int64_t first_utc;
    int64_t last_utc;
    uint32_t receipt;
    uint16_t count;
    uint16_t puts;
} icash_absent_row;

typedef struct icash_absent {
    icash_absent_row rows[ICASH_ABSENT_CAP];
    uint32_t next;
    uint32_t reserved;
} icash_absent;

_Static_assert(sizeof(icash_absent_row) == 24, "an absent row is 24 bytes");
_Static_assert(offsetof(icash_absent_row, puts) == 22, "the puts are the high half of the old count");
_Static_assert(offsetof(icash_absent, next) == 384, "icash_absent has no implicit padding");
_Static_assert(sizeof(icash_absent) == 392, "the absent table is 392 bytes");

__attribute__((warn_unused_result)) const icash_absent_row *icash_absent_of(const icash_absent *table, uint32_t receipt);
void icash_absent_track(icash_absent *table, uint32_t receipt);
void icash_absent_drop(icash_absent *table, uint32_t receipt);
void icash_absent_clear(icash_absent *table, uint32_t receipt);
void icash_absent_give_up(icash_absent *table, uint32_t receipt);
void icash_absent_note(icash_absent *table, uint32_t receipt, int64_t seconds);
__attribute__((warn_unused_result)) uint32_t icash_absent_count(const icash_absent *table, uint32_t receipt);
__attribute__((warn_unused_result)) bool icash_absent_spent(const icash_absent *table, uint32_t receipt);
__attribute__((warn_unused_result)) bool icash_absent_given_up(const icash_absent *table, uint32_t receipt);
__attribute__((warn_unused_result)) bool icash_absent_due(const icash_absent *table, uint32_t receipt, int64_t seconds);

#endif
