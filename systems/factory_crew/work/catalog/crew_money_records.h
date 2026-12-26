#ifndef SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_MONEY_RECORDS_H
#define SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_MONEY_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_account_records.h"

enum { CREW_WINDOW_MOST = 32, CREW_LIMIT_GROUP_MOST = 32, CREW_RESETS_MOST = 32 };

enum { CREW_WINDOW_HOURS = 1, CREW_WINDOW_WEEK = 2, CREW_WINDOW_MONTH = 3 };

enum {
    CREW_LIMIT_WHOLE_ACCOUNT = 0,
    CREW_LIMIT_ANTHROPIC_OVERAGE = 1,
    CREW_LIMIT_GOOGLE_GEMINI = 1,
    CREW_LIMIT_GOOGLE_OTHERS = 2
};

enum {
    CREW_LIMIT_EMPTY = 1,
    CREW_LIMIT_STALE = 2,
    CREW_LIMIT_NO_PACE = 3,
    CREW_LIMIT_NO_RESET = 4,
    CREW_LIMIT_LASTS = 5,
    CREW_LIMIT_MAY_EMPTY = 6,
    CREW_LIMIT_EMPTIES = 7
};

enum {
    CREW_LIMIT_KNOWN_USED = 1,
    CREW_LIMIT_KNOWN_RESET = 2,
    CREW_LIMIT_KNOWN_PACE = 4,
    CREW_LIMIT_KNOWN_EARLY = 8,
    CREW_LIMIT_KNOWN_LATE = 16,
    CREW_LIMIT_KNOWN_ALL = 31
};

enum { CREW_FROM_USAGE = 1, CREW_FROM_REFUSAL = 2 };

enum { CREW_PACE_NOT_KNOWN = 0, CREW_PACE_FITS = 1, CREW_PACE_FAST = 2, CREW_PACE_SLOW = 3 };

enum { CREW_MONTH = 1, CREW_ONCE = 2 };

enum { CREW_PURSE_KEY = 1, CREW_PURSE_SERVICE = 2, CREW_PURSE_COMMON = 3 };

enum { CREW_AMOUNT_COMPUTED = 1, CREW_AMOUNT_TOLD = 2, CREW_AMOUNT_BILL = 3 };

static const uint64_t CREW_ANSWER_WHOLE_RUN = INT64_MAX;

enum { CREW_SHUT_LIMIT = 1, CREW_SHUT_OVER_RESERVED = 2, CREW_SHUT_ABOVE = 3 };

typedef struct crew_limit_seen {
    uint64_t account;
    int64_t read_us;
    int64_t resets_us;
    int64_t early_end_us;
    int64_t late_end_us;
    uint32_t used_ppm;
    uint32_t pace_ppm_per_hour;
    uint8_t window;
    uint8_t state;
    uint8_t known;
    uint8_t source;
    uint8_t limit_group;
    uint8_t reserved[3];
} crew_limit_seen;

typedef struct crew_pace_changed {
    uint64_t account;
    uint64_t owner;
    int64_t since_us;
    int64_t resets_us;
    uint32_t forecast_ppm;
    uint32_t goal_ppm;
    uint8_t window;
    uint8_t state;
    uint8_t limit_group;
    uint8_t reserved[5];
} crew_pace_changed;

typedef struct crew_reset_held {
    uint64_t account;
    uint64_t person;
    int64_t valid_until_us;
    uint8_t count;
    uint8_t reserved[7];
} crew_reset_held;

typedef struct crew_purse_set {
    uint64_t purse;
    uint64_t above;
    uint64_t person;
    uint64_t login;
    uint64_t limit;
    uint64_t act;
    uint8_t period;
    uint8_t kind;
    uint8_t reserved[6];
} crew_purse_set;

typedef struct crew_purse_used {
    uint64_t purse;
    uint64_t run;
    uint64_t answer;
    uint64_t amount;
    uint8_t basis;
    uint8_t reserved[7];
} crew_purse_used;

typedef struct crew_purse_shut {
    uint64_t purse;
    uint64_t used;
    uint64_t limit;
    uint8_t reason;
    uint8_t reserved[7];
} crew_purse_shut;

_Static_assert(sizeof(crew_limit_seen) == 56, "crew_limit_seen is 56 bytes");
_Static_assert(offsetof(crew_limit_seen, account) == 0, "crew_limit_seen.account is at 0");
_Static_assert(offsetof(crew_limit_seen, read_us) == 8, "crew_limit_seen.read_us is at 8");
_Static_assert(offsetof(crew_limit_seen, resets_us) == 16, "crew_limit_seen.resets_us is at 16");
_Static_assert(offsetof(crew_limit_seen, early_end_us) == 24, "crew_limit_seen.early_end_us is at 24");
_Static_assert(offsetof(crew_limit_seen, late_end_us) == 32, "crew_limit_seen.late_end_us is at 32");
_Static_assert(offsetof(crew_limit_seen, used_ppm) == 40, "crew_limit_seen.used_ppm is at 40");
_Static_assert(offsetof(crew_limit_seen, pace_ppm_per_hour) == 44, "crew_limit_seen.pace_ppm_per_hour is at 44");
_Static_assert(offsetof(crew_limit_seen, window) == 48, "crew_limit_seen.window is at 48");
_Static_assert(offsetof(crew_limit_seen, state) == 49, "crew_limit_seen.state is at 49");
_Static_assert(offsetof(crew_limit_seen, known) == 50, "crew_limit_seen.known is at 50");
_Static_assert(offsetof(crew_limit_seen, source) == 51, "crew_limit_seen.source is at 51");
_Static_assert(offsetof(crew_limit_seen, limit_group) == 52, "crew_limit_seen.limit_group is at 52");
_Static_assert(offsetof(crew_limit_seen, reserved) == 53, "crew_limit_seen.reserved is at 53");

_Static_assert(sizeof(crew_pace_changed) == 48, "crew_pace_changed is 48 bytes");
_Static_assert(offsetof(crew_pace_changed, account) == 0, "crew_pace_changed.account is at 0");
_Static_assert(offsetof(crew_pace_changed, owner) == 8, "crew_pace_changed.owner is at 8");
_Static_assert(offsetof(crew_pace_changed, since_us) == 16, "crew_pace_changed.since_us is at 16");
_Static_assert(offsetof(crew_pace_changed, resets_us) == 24, "crew_pace_changed.resets_us is at 24");
_Static_assert(offsetof(crew_pace_changed, forecast_ppm) == 32, "crew_pace_changed.forecast_ppm is at 32");
_Static_assert(offsetof(crew_pace_changed, goal_ppm) == 36, "crew_pace_changed.goal_ppm is at 36");
_Static_assert(offsetof(crew_pace_changed, window) == 40, "crew_pace_changed.window is at 40");
_Static_assert(offsetof(crew_pace_changed, state) == 41, "crew_pace_changed.state is at 41");
_Static_assert(offsetof(crew_pace_changed, limit_group) == 42, "crew_pace_changed.limit_group is at 42");
_Static_assert(offsetof(crew_pace_changed, reserved) == 43, "crew_pace_changed.reserved is at 43");

_Static_assert(sizeof(crew_reset_held) == 32, "crew_reset_held is 32 bytes");
_Static_assert(offsetof(crew_reset_held, account) == 0, "crew_reset_held.account is at 0");
_Static_assert(offsetof(crew_reset_held, person) == 8, "crew_reset_held.person is at 8");
_Static_assert(offsetof(crew_reset_held, valid_until_us) == 16, "crew_reset_held.valid_until_us is at 16");
_Static_assert(offsetof(crew_reset_held, count) == 24, "crew_reset_held.count is at 24");
_Static_assert(offsetof(crew_reset_held, reserved) == 25, "crew_reset_held.reserved is at 25");

_Static_assert(sizeof(crew_purse_set) == 56, "crew_purse_set is 56 bytes");
_Static_assert(offsetof(crew_purse_set, purse) == 0, "crew_purse_set.purse is at 0");
_Static_assert(offsetof(crew_purse_set, above) == 8, "crew_purse_set.above is at 8");
_Static_assert(offsetof(crew_purse_set, person) == 16, "crew_purse_set.person is at 16");
_Static_assert(offsetof(crew_purse_set, login) == 24, "crew_purse_set.login is at 24");
_Static_assert(offsetof(crew_purse_set, limit) == 32, "crew_purse_set.limit is at 32");
_Static_assert(offsetof(crew_purse_set, act) == 40, "crew_purse_set.act is at 40");
_Static_assert(offsetof(crew_purse_set, period) == 48, "crew_purse_set.period is at 48");
_Static_assert(offsetof(crew_purse_set, kind) == 49, "crew_purse_set.kind is at 49");
_Static_assert(offsetof(crew_purse_set, reserved) == 50, "crew_purse_set.reserved is at 50");

_Static_assert(sizeof(crew_purse_used) == 40, "crew_purse_used is 40 bytes");
_Static_assert(offsetof(crew_purse_used, purse) == 0, "crew_purse_used.purse is at 0");
_Static_assert(offsetof(crew_purse_used, run) == 8, "crew_purse_used.run is at 8");
_Static_assert(offsetof(crew_purse_used, answer) == 16, "crew_purse_used.answer is at 16");
_Static_assert(offsetof(crew_purse_used, amount) == 24, "crew_purse_used.amount is at 24");
_Static_assert(offsetof(crew_purse_used, basis) == 32, "crew_purse_used.basis is at 32");
_Static_assert(offsetof(crew_purse_used, reserved) == 33, "crew_purse_used.reserved is at 33");

_Static_assert(sizeof(crew_purse_shut) == 32, "crew_purse_shut is 32 bytes");
_Static_assert(offsetof(crew_purse_shut, purse) == 0, "crew_purse_shut.purse is at 0");
_Static_assert(offsetof(crew_purse_shut, used) == 8, "crew_purse_shut.used is at 8");
_Static_assert(offsetof(crew_purse_shut, limit) == 16, "crew_purse_shut.limit is at 16");
_Static_assert(offsetof(crew_purse_shut, reason) == 24, "crew_purse_shut.reason is at 24");
_Static_assert(offsetof(crew_purse_shut, reserved) == 25, "crew_purse_shut.reserved is at 25");

extern const ev_entry crew_limit_seen_entry;
extern const ev_entry crew_pace_changed_entry;
extern const ev_entry crew_reset_held_entry;
extern const ev_entry crew_purse_set_entry;
extern const ev_entry crew_purse_used_entry;
extern const ev_entry crew_purse_shut_entry;

#endif
