#ifndef SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_WORLD_H
#define SYSTEMS_MONEY_BOOKS_MONTHEND_TESTS_MONTHEND_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/books/monthend/tests/monthend_bench.h"

enum {
    WORLD_PERSON = 41,
    WORLD_OTHER_PERSON = 42,
    WORLD_DAY_S = 86400,
    WORLD_NOON_S = 43200,
    WORLD_LAST_SECOND = 86399,
    WORLD_DECIDED_ON = 10
};

typedef struct world_mark {
    books_monthend_confirm request;
    int64_t seconds;
} world_mark;

typedef struct world_close {
    books_monthend_closed fact;
    int64_t seconds;
} world_close;

typedef struct world_reopen {
    books_monthend_reopen request;
    int64_t seconds;
} world_reopen;

typedef struct world_class {
    books_monthend_set_supplier_class request;
    int64_t seconds;
} world_class;

extern const char world_eik_short[];
extern const char world_eik_long[];
extern const char world_eik_other[];

__attribute__((warn_unused_result)) int32_t world_month(const char *text);
__attribute__((warn_unused_result)) int32_t world_day_of(int32_t month_first, int32_t day_of_month);
__attribute__((warn_unused_result)) int64_t world_local_utc(int32_t day, int32_t second_of_day);
__attribute__((warn_unused_result)) int64_t world_decided_after(int32_t month_first);
__attribute__((warn_unused_result)) bool world_is(core_str_t text, const char *expected);

__attribute__((warn_unused_result)) world_mark world_confirm(int32_t month_first, uint8_t item, uint8_t action, const char *note);
__attribute__((warn_unused_result)) world_mark world_waiver(int32_t month_first, uint8_t item, uint8_t subject, const char *note);
void world_set_note(world_mark *mark, const char *note);
__attribute__((warn_unused_result)) world_close world_closing(int32_t month_first);
__attribute__((warn_unused_result)) world_reopen world_reopening(int32_t month_first, const char *note);
__attribute__((warn_unused_result)) world_class world_class_of(const char *eik, uint8_t class_kind);
void world_eik_of(uint32_t seed, char eik[MONTHEND_EIK_BYTES]);
__attribute__((warn_unused_result)) books_monthend_marked monthend_world_key(int32_t month_first, uint8_t item, uint8_t subject, uint8_t report);
__attribute__((warn_unused_result)) books_monthend_marked world_marked(const world_mark *mark);

__attribute__((warn_unused_result)) uint8_t world_mark_outcome(const world_mark *mark);
__attribute__((warn_unused_result)) uint8_t world_close_outcome(const world_close *closing);
__attribute__((warn_unused_result)) uint8_t world_reopen_outcome(const world_reopen *reopen);
__attribute__((warn_unused_result)) uint8_t world_class_outcome(const world_class *entry);
__attribute__((warn_unused_result)) bool world_close_month(int32_t month_first);
__attribute__((warn_unused_result)) const monthend_mark_row *world_held(int32_t month_first, uint8_t item, uint8_t subject, uint8_t report);

#endif
