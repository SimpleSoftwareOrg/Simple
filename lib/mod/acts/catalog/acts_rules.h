#ifndef LIB_MOD_ACTS_CATALOG_ACTS_RULES_H
#define LIB_MOD_ACTS_CATALOG_ACTS_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ACTS_FROM_ONE_ASKER_MOST = 16, ACTS_WAIT_DAYS = 7, ACTS_USE_MINUTES = 10 };

typedef enum acts_answer {
    ACTS_COUNTS = 0,
    ACTS_NOT_OPEN,
    ACTS_OTHER_QUESTION,
    ACTS_HAS_ITS_YES,
    ACTS_TIME_UNKNOWN,
    ACTS_IS_OVER,
    ACTS_NOT_THEIR_PASSKEY,
    ACTS_NO_MEMBER,
    ACTS_NOT_THEIRS,
    ACTS_NEEDS_A_SECOND
} acts_answer;

typedef enum acts_asking {
    ACTS_IS_NEW = 0,
    ACTS_IS_KNOWN,
    ACTS_CAME_TOO_LATE,
    ACTS_CAME_WITHOUT_TIME,
    ACTS_ASKER_FULL,
    ACTS_ALL_FULL
} acts_asking;

typedef enum acts_use {
    ACTS_USE_NOW = 0,
    ACTS_USE_NOT_MINE,
    ACTS_USE_OTHER_ACT,
    ACTS_USE_OLD_CLOCK,
    ACTS_USE_NO_TIME,
    ACTS_USE_TOO_EARLY,
    ACTS_USE_TOO_LATE
} acts_use;

typedef struct acts_own_clock {
    uint64_t accepted_seq;
    uint64_t tick_seq;
    int64_t tick_time_us;
} acts_own_clock;

typedef struct acts_rights {
    const people_members *members;
    const people_teams *teams;
    const passkeys_keys *keys;
} acts_rights;

__attribute__((warn_unused_result)) uint32_t acts_held(const acts_waiting *waiting);
__attribute__((warn_unused_result)) const acts_open *acts_of(const acts_waiting *waiting, uint64_t act);
__attribute__((warn_unused_result)) const acts_open *acts_listed(const acts_waiting *waiting, uint32_t index);

__attribute__((warn_unused_result)) int64_t acts_end_asked(const acts_asked *event, int64_t asked_us);
__attribute__((warn_unused_result)) int64_t acts_end_agreed(int64_t agreed_us);
__attribute__((warn_unused_result)) bool acts_over(const acts_open *act, int64_t now_us);

__attribute__((warn_unused_result)) acts_asking acts_may_ask(const acts_waiting *waiting, const acts_asked *event, int64_t now_us);
__attribute__((warn_unused_result)) acts_answer acts_may_agree(const acts_rights *rights, const acts_open *act, uint32_t person);
__attribute__((warn_unused_result)) acts_answer acts_yes_fits(const acts_waiting *waiting, const acts_agreed *event, int64_t now_us);
__attribute__((warn_unused_result)) acts_answer acts_yes_allowed(const acts_rights *rights, const acts_open *act, const acts_agreed *event);

__attribute__((warn_unused_result)) acts_use acts_may_use(const acts_asked *asked, const acts_accepted *accepted, const acts_own_clock *clock);

__attribute__((warn_unused_result)) bool acts_wiring_good(const ev_application *application);

#endif
