#ifndef LIB_DS_LANDOWED_LANDOWED_H
#define LIB_DS_LANDOWED_LANDOWED_H

#include <stdbool.h>
#include <stdint.h>

enum { LANDOWED_FOLDERS = 32, LANDOWED_OFFERS = 64, LANDOWED_ROWS = 256, LANDOWED_OVERDUE_S = 86400 };

typedef enum {
    LANDOWED_NO_FACT = 0,
    LANDOWED_BREAKS_NAMED,
    LANDOWED_BREAKS_AGREED,
    LANDOWED_OFFER_GONE,
    LANDOWED_LANDED,
    LANDOWED_TASK_OPENED,
    LANDOWED_CHECK_GREEN
} landowed_kind;

typedef struct landowed_change {
    uint32_t change;
    uint32_t version;
} landowed_change;

typedef struct landowed_red {
    uint64_t folder;
    uint32_t check;
} landowed_red;

typedef struct landowed_build {
    const landowed_change *changes;
    const landowed_red *reds;
    uint32_t change_count;
    uint32_t red_count;
} landowed_build;

typedef struct landowed_fact {
    landowed_kind kind;
    landowed_change change;
    const uint64_t *folders;
    uint32_t folder_count;
    uint32_t landing;
    uint32_t time_s;
    uint32_t task;
    landowed_build build;
    landowed_red red;
} landowed_fact;

typedef struct landowed_offer {
    landowed_change change;
    uint32_t agreed;
    uint32_t folder_count;
    uint64_t folders[LANDOWED_FOLDERS];
} landowed_offer;

typedef struct landowed_row {
    uint64_t folder;
    uint32_t check;
    uint32_t change;
    uint32_t landing;
    uint32_t red_landing;
    uint32_t since_s;
    uint32_t task;
} landowed_row;

_Static_assert(sizeof(landowed_offer) == 272, "an offer is 272 bytes without a gap");
_Static_assert(sizeof(landowed_row) == 32, "a row is 32 bytes without a gap");

typedef struct landowed {
    uint32_t newest_landing;
    uint32_t offer_count;
    uint32_t row_count;
    landowed_offer offers[LANDOWED_OFFERS];
    landowed_row rows[LANDOWED_ROWS];
} landowed;

typedef enum {
    LANDOWED_APPLIED = 0,
    LANDOWED_UNKNOWN_FACT,
    LANDOWED_NO_FOLDERS,
    LANDOWED_TOO_MANY_FOLDERS,
    LANDOWED_OLD_VERSION,
    LANDOWED_OFFERS_FULL,
    LANDOWED_NO_SUCH_OFFER,
    LANDOWED_AGREED_ALREADY,
    LANDOWED_OLD_LANDING,
    LANDOWED_RED_NOT_NAMED,
    LANDOWED_RED_NOT_AGREED,
    LANDOWED_ROWS_FULL,
    LANDOWED_NOT_OWED,
    LANDOWED_NO_TASK,
    LANDOWED_OLD_GREEN,
    LANDOWED_NO_SUCH_LANDING
} landowed_rc;

typedef enum { LANDOWED_NOT_NAMED = 0, LANDOWED_NOT_AGREED, LANDOWED_AGREED, LANDOWED_OWED } landowed_why;

typedef struct landowed_answer {
    landowed_why why;
    uint32_t change;
    uint32_t landing;
} landowed_answer;

__attribute__((warn_unused_result)) landowed_rc landowed_apply(landowed *table, const landowed_fact *fact);
__attribute__((warn_unused_result)) landowed_answer landowed_look(const landowed *table, const landowed_build *build, const landowed_red *red);
__attribute__((warn_unused_result)) landowed_rc landowed_may_land(const landowed *table, const landowed_build *build);
__attribute__((warn_unused_result)) bool landowed_holds_good(const landowed *table, uint32_t landing);
__attribute__((warn_unused_result)) bool landowed_overdue(const landowed_row *row, uint32_t now_s);

#endif
