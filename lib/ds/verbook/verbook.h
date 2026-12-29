#ifndef LIB_DS_VERBOOK_VERBOOK_H
#define LIB_DS_VERBOOK_VERBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    VERBOOK_DIGEST = 32,
    VERBOOK_ROWS = 128,
    VERBOOK_LAST = 5,
    VERBOOK_REASON = 60,
    VERBOOK_TEXT_HEAD = 10 + 26 + 47 + 36 + 4,
    VERBOOK_TEXT_ROW = 10 + 1 + 64 + 1 + 20 + 1 + 20 + 1 + 20 + 1 + VERBOOK_REASON,
    VERBOOK_TEXT_MOST = VERBOOK_TEXT_HEAD + VERBOOK_ROWS * VERBOOK_TEXT_ROW + 1
};

typedef enum {
    VERBOOK_WAITING = 1,
    VERBOOK_CURRENT,
    VERBOOK_EARLIER,
    VERBOOK_TAKEN_BACK,
    VERBOOK_REMEMBERED,
    VERBOOK_BARRED
} verbook_state;

typedef enum { VERBOOK_BY_PERSON = 1, VERBOOK_BY_FACTORY, VERBOOK_BY_UNSTEADY_TEST } verbook_freezer;

typedef enum { VERBOOK_FILE_MISSING = 0, VERBOOK_FILE_DAMAGED, VERBOOK_FILE_WHOLE } verbook_file;

typedef enum {
    VERBOOK_DONE = 0,
    VERBOOK_UNKNOWN_SENDER,
    VERBOOK_OLD_NUMBER,
    VERBOOK_INCOMPLETE,
    VERBOOK_NOT_HERE,
    VERBOOK_NOT_WHOLE,
    VERBOOK_IS_BARRED,
    VERBOOK_RUNS_ALREADY,
    VERBOOK_HELD,
    VERBOOK_NO_SUCH_TIME,
    VERBOOK_FROZEN_BY_PERSON,
    VERBOOK_FROZEN_BY_FACTORY,
    VERBOOK_FROZEN_BY_UNSTEADY_TEST,
    VERBOOK_QUIET_TIME,
    VERBOOK_FULL,
    VERBOOK_NOTHING_WAITS,
    VERBOOK_NOTHING_BEFORE,
    VERBOOK_NOT_KEPT,
    VERBOOK_WAS_TAKEN_BACK,
    VERBOOK_NO_PERSON,
    VERBOOK_NO_SUCH_FREEZER,
    VERBOOK_IS_SO_ALREADY
} verbook_rc;

typedef struct verbook_digest {
    uint8_t bytes[VERBOOK_DIGEST];
} verbook_digest;

typedef struct verbook_weekly {
    uint32_t days;
    uint32_t from_minute;
    uint32_t until_minute;
} verbook_weekly;

typedef struct verbook_dates {
    int32_t from_day;
    uint32_t from_minute;
    int32_t until_day;
    uint32_t until_minute;
} verbook_dates;

typedef struct verbook_setup {
    const uint64_t *senders;
    const verbook_weekly *weekly;
    const verbook_dates *dates;
    uint32_t sender_count;
    uint32_t weekly_count;
    uint32_t dates_count;
    int32_t base_offset_s;
} verbook_setup;

typedef struct verbook_order {
    verbook_digest digest;
    uint64_t sender;
    uint64_t number;
    uint64_t ordered_s;
    verbook_file file;
    uint64_t in_spite_of_person;
    core_str_t in_spite_of_reason;
} verbook_order;

typedef struct verbook_row {
    verbook_digest digest;
    uint64_t number;
    uint64_t arrived_s;
    uint64_t in_spite_of_person;
    char in_spite_of_reason[VERBOOK_REASON];
    verbook_state state;
} verbook_row;

typedef struct verbook_hold {
    uint64_t number;
    uint64_t time_s;
} verbook_hold;

typedef struct verbook {
    verbook_row rows[VERBOOK_ROWS];
    verbook_hold hold;
    uint64_t last;
    uint32_t count;
    uint32_t freezers;
} verbook;

_Static_assert(sizeof(verbook_row) == 120, "a row has no hidden bytes");
_Static_assert(sizeof(verbook) == 15392, "a table has no hidden bytes");

__attribute__((warn_unused_result)) verbook_rc verbook_take_order(verbook *book, const verbook_setup *setup, const verbook_order *order, uint64_t now_s);
__attribute__((warn_unused_result)) verbook_rc verbook_make_current(verbook *book, const verbook_setup *setup, uint64_t now_s);
__attribute__((warn_unused_result)) verbook_rc verbook_go_back(verbook *book, const verbook_digest *to, uint64_t now_s);
__attribute__((warn_unused_result)) verbook_rc verbook_lift_hold(verbook *book, uint64_t person);
__attribute__((warn_unused_result)) verbook_rc verbook_bar(verbook *book, const verbook_digest *digest, uint64_t now_s);
__attribute__((warn_unused_result)) verbook_rc verbook_freeze(verbook *book, verbook_freezer freezer, uint64_t person);
__attribute__((warn_unused_result)) verbook_rc verbook_thaw(verbook *book, verbook_freezer freezer, uint64_t person);

__attribute__((warn_unused_result)) const verbook_row *verbook_first(const verbook *book, verbook_state state);
__attribute__((warn_unused_result)) bool verbook_may_delete(const verbook *book, const verbook_digest *digest);

__attribute__((warn_unused_result)) bool verbook_write(const verbook *book, core_buf_t *into);
__attribute__((warn_unused_result)) bool verbook_read(core_str_t text, verbook *book);

#endif
