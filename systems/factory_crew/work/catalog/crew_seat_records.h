#ifndef SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_SEAT_RECORDS_H
#define SYSTEMS_FACTORY_CREW_WORK_CATALOG_CREW_SEAT_RECORDS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_account_records.h"

enum { CREW_JOB_MOST = 32, CREW_RUNG_MOST = 7, CREW_FAULTS_MOST = 32, CREW_PLACE_MOST = 16 };

enum {
    CREW_JOB_ANALYST = 1,
    CREW_JOB_DESIGNER = 2,
    CREW_JOB_CRITIC = 3,
    CREW_JOB_CODER = 4,
    CREW_JOB_READER = 5,
    CREW_JOB_INVESTIGATOR = 6,
    CREW_JOB_CLERK = 7,
    CREW_JOB_LEAD = 8,
    CREW_JOB_ANSWERER = 9
};

enum { CREW_PLAIN = 1, CREW_HARD = 2 };

enum { CREW_CLAUDE_CODE = 1, CREW_ANTIGRAVITY = 2, CREW_OPENCODE_PROGRAM = 3 };

enum {
    CREW_EFFORT_NOT_SET = 0,
    CREW_EFFORT_LOW = 1,
    CREW_EFFORT_MEDIUM = 2,
    CREW_EFFORT_HIGH = 3,
    CREW_EFFORT_HIGHER = 4,
    CREW_EFFORT_MOST = 5
};

enum { CREW_NOW = 1, CREW_HIGH = 2, CREW_USUAL = 3, CREW_LATER = 4 };

enum { CREW_FROM_OWNER = 1, CREW_FROM_USER = 2, CREW_FROM_FACTORY = 3, CREW_FROM_FOREIGN = 4 };

enum { CREW_MARK_ANOTHER_MODEL = 1 };

enum {
    CREW_GIVEN_FIRST = 1,
    CREW_GIVEN_FAULTS = 2,
    CREW_GIVEN_OTHER_VENDOR = 3,
    CREW_GIVEN_TRIAL = 4,
    CREW_GIVEN_MORE_WANTED = 5,
    CREW_GIVEN_WARM = 6
};

enum {
    CREW_WAITS_LIMIT = 1,
    CREW_WAITS_PACE = 2,
    CREW_WAITS_WORD = 3,
    CREW_WAITS_ACCOUNT_BUSY = 4,
    CREW_WAITS_SEATS_FULL = 5,
    CREW_WAITS_NO_ACCOUNT = 6,
    CREW_WAITS_NEEDS_KEY = 7,
    CREW_WAITS_PURSE = 8,
    CREW_WAITS_GOAL_PRICE = 9,
    CREW_WAITS_NOTHING_LEFT = 10,
    CREW_WAITS_NO_MODEL = 11,
    CREW_WAITS_LOGIN = 12,
    CREW_WAITS_HALTED = 13,
    CREW_WAITS_PERSON = 14,
    CREW_WAITS_LIMIT_NOT_KNOWN = 15,
    CREW_WAITS_LIST_FULL = 16
};

enum { CREW_STILL_WAITS = 1, CREW_STILL_RUNS = 2, CREW_STILL_RESTS = 3 };

enum {
    CREW_ENDED_DONE = 1,
    CREW_ENDED_FAILED = 2,
    CREW_ENDED_LACKS_RESULT = 3,
    CREW_ENDED_QUESTION = 4,
    CREW_ENDED_LIMIT = 5,
    CREW_ENDED_LOGIN = 6,
    CREW_ENDED_TIME = 7,
    CREW_ENDED_KILLED = 8,
    CREW_ENDED_MEMORY = 9,
    CREW_ENDED_DISK_SPACE = 10,
    CREW_ENDED_DROPPED = 11,
    CREW_ENDED_REFUSED = 12,
    CREW_ENDED_WITHDRAWN = 13
};

enum {
    CREW_ITEM_DONE = 1,
    CREW_ITEM_BACK = 2,
    CREW_ITEM_UP = 3,
    CREW_ITEM_QUESTION = 4,
    CREW_ITEM_WORK_FAULT = 5,
    CREW_ITEM_OUTSIDE_FAULT = 6,
    CREW_ITEM_LIMIT = 7
};

typedef struct crew_step {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} crew_step;

typedef struct crew_role_set {
    uint64_t person;
    uint64_t exam;
    uint8_t job;
    uint8_t work_class;
    uint8_t rung;
    uint8_t program;
    uint8_t effort;
    uint8_t vendor;
    uint16_t model_bytes;
} crew_role_set;

typedef struct crew_seat_asked {
    crew_step step;
    uint64_t item;
    uint64_t goal;
    uint64_t person;
    uint64_t run_before;
    uint64_t tokens_left;
    uint32_t minutes_left;
    uint8_t job;
    uint8_t work_class;
    uint8_t is_public;
    uint8_t faults;
    uint8_t level;
    uint8_t worst_origin;
    uint8_t own_work;
    uint8_t place;
    uint8_t marks;
    uint8_t reserved[3];
} crew_seat_asked;

typedef struct crew_seat_given {
    uint64_t asked;
    uint64_t item;
    uint64_t goal;
    uint64_t account;
    uint64_t person;
    uint64_t goes_on;
    uint64_t purse;
    uint64_t reserved_amount;
    uint32_t expected_ppm;
    uint16_t model_bytes;
    uint8_t job;
    uint8_t work_class;
    uint8_t program;
    uint8_t rung;
    uint8_t effort;
    uint8_t reason;
    uint8_t own_work;
    uint8_t reserved[3];
} crew_seat_given;

typedef struct crew_seat_waits {
    uint64_t asked;
    uint64_t account;
    int64_t until_us;
    uint8_t reason;
    uint8_t reserved[7];
} crew_seat_waits;

typedef struct crew_seat_still {
    crew_step step;
    uint64_t asked;
    int64_t until_us;
    uint8_t state;
    uint8_t reserved[7];
} crew_seat_still;

typedef struct crew_seat_ended {
    uint64_t run;
    uint64_t asked;
    uint64_t account;
    int64_t resets_us;
    uint64_t tokens;
    uint32_t seconds;
    uint8_t verdict;
    uint8_t item_end;
    uint8_t worst_origin;
    uint8_t resting;
} crew_seat_ended;

_Static_assert(sizeof(crew_step) == 16, "crew_step is 16 bytes");

_Static_assert(sizeof(crew_role_set) == 24, "crew_role_set is 24 bytes");
_Static_assert(offsetof(crew_role_set, person) == 0, "crew_role_set.person is at 0");
_Static_assert(offsetof(crew_role_set, exam) == 8, "crew_role_set.exam is at 8");
_Static_assert(offsetof(crew_role_set, job) == 16, "crew_role_set.job is at 16");
_Static_assert(offsetof(crew_role_set, work_class) == 17, "crew_role_set.work_class is at 17");
_Static_assert(offsetof(crew_role_set, rung) == 18, "crew_role_set.rung is at 18");
_Static_assert(offsetof(crew_role_set, program) == 19, "crew_role_set.program is at 19");
_Static_assert(offsetof(crew_role_set, effort) == 20, "crew_role_set.effort is at 20");
_Static_assert(offsetof(crew_role_set, vendor) == 21, "crew_role_set.vendor is at 21");
_Static_assert(offsetof(crew_role_set, model_bytes) == 22, "crew_role_set.model_bytes is at 22");

_Static_assert(sizeof(crew_seat_asked) == 72, "crew_seat_asked is 72 bytes");
_Static_assert(offsetof(crew_seat_asked, step.seq) == 0, "crew_seat_asked.step.seq is at 0");
_Static_assert(offsetof(crew_seat_asked, step.cluster) == 8, "crew_seat_asked.step.cluster is at 8");
_Static_assert(offsetof(crew_seat_asked, step.epoch) == 12, "crew_seat_asked.step.epoch is at 12");
_Static_assert(offsetof(crew_seat_asked, item) == 16, "crew_seat_asked.item is at 16");
_Static_assert(offsetof(crew_seat_asked, goal) == 24, "crew_seat_asked.goal is at 24");
_Static_assert(offsetof(crew_seat_asked, person) == 32, "crew_seat_asked.person is at 32");
_Static_assert(offsetof(crew_seat_asked, run_before) == 40, "crew_seat_asked.run_before is at 40");
_Static_assert(offsetof(crew_seat_asked, tokens_left) == 48, "crew_seat_asked.tokens_left is at 48");
_Static_assert(offsetof(crew_seat_asked, minutes_left) == 56, "crew_seat_asked.minutes_left is at 56");
_Static_assert(offsetof(crew_seat_asked, job) == 60, "crew_seat_asked.job is at 60");
_Static_assert(offsetof(crew_seat_asked, work_class) == 61, "crew_seat_asked.work_class is at 61");
_Static_assert(offsetof(crew_seat_asked, is_public) == 62, "crew_seat_asked.is_public is at 62");
_Static_assert(offsetof(crew_seat_asked, faults) == 63, "crew_seat_asked.faults is at 63");
_Static_assert(offsetof(crew_seat_asked, level) == 64, "crew_seat_asked.level is at 64");
_Static_assert(offsetof(crew_seat_asked, worst_origin) == 65, "crew_seat_asked.worst_origin is at 65");
_Static_assert(offsetof(crew_seat_asked, own_work) == 66, "crew_seat_asked.own_work is at 66");
_Static_assert(offsetof(crew_seat_asked, place) == 67, "crew_seat_asked.place is at 67");
_Static_assert(offsetof(crew_seat_asked, marks) == 68, "crew_seat_asked.marks is at 68");
_Static_assert(offsetof(crew_seat_asked, reserved) == 69, "crew_seat_asked.reserved is at 69");

_Static_assert(sizeof(crew_seat_given) == 80, "crew_seat_given is 80 bytes");
_Static_assert(offsetof(crew_seat_given, asked) == 0, "crew_seat_given.asked is at 0");
_Static_assert(offsetof(crew_seat_given, item) == 8, "crew_seat_given.item is at 8");
_Static_assert(offsetof(crew_seat_given, goal) == 16, "crew_seat_given.goal is at 16");
_Static_assert(offsetof(crew_seat_given, account) == 24, "crew_seat_given.account is at 24");
_Static_assert(offsetof(crew_seat_given, person) == 32, "crew_seat_given.person is at 32");
_Static_assert(offsetof(crew_seat_given, goes_on) == 40, "crew_seat_given.goes_on is at 40");
_Static_assert(offsetof(crew_seat_given, purse) == 48, "crew_seat_given.purse is at 48");
_Static_assert(offsetof(crew_seat_given, reserved_amount) == 56, "crew_seat_given.reserved_amount is at 56");
_Static_assert(offsetof(crew_seat_given, expected_ppm) == 64, "crew_seat_given.expected_ppm is at 64");
_Static_assert(offsetof(crew_seat_given, model_bytes) == 68, "crew_seat_given.model_bytes is at 68");
_Static_assert(offsetof(crew_seat_given, job) == 70, "crew_seat_given.job is at 70");
_Static_assert(offsetof(crew_seat_given, work_class) == 71, "crew_seat_given.work_class is at 71");
_Static_assert(offsetof(crew_seat_given, program) == 72, "crew_seat_given.program is at 72");
_Static_assert(offsetof(crew_seat_given, rung) == 73, "crew_seat_given.rung is at 73");
_Static_assert(offsetof(crew_seat_given, effort) == 74, "crew_seat_given.effort is at 74");
_Static_assert(offsetof(crew_seat_given, reason) == 75, "crew_seat_given.reason is at 75");
_Static_assert(offsetof(crew_seat_given, own_work) == 76, "crew_seat_given.own_work is at 76");
_Static_assert(offsetof(crew_seat_given, reserved) == 77, "crew_seat_given.reserved is at 77");

_Static_assert(sizeof(crew_seat_waits) == 32, "crew_seat_waits is 32 bytes");
_Static_assert(offsetof(crew_seat_waits, asked) == 0, "crew_seat_waits.asked is at 0");
_Static_assert(offsetof(crew_seat_waits, account) == 8, "crew_seat_waits.account is at 8");
_Static_assert(offsetof(crew_seat_waits, until_us) == 16, "crew_seat_waits.until_us is at 16");
_Static_assert(offsetof(crew_seat_waits, reason) == 24, "crew_seat_waits.reason is at 24");
_Static_assert(offsetof(crew_seat_waits, reserved) == 25, "crew_seat_waits.reserved is at 25");

_Static_assert(sizeof(crew_seat_still) == 40, "crew_seat_still is 40 bytes");
_Static_assert(offsetof(crew_seat_still, step.seq) == 0, "crew_seat_still.step.seq is at 0");
_Static_assert(offsetof(crew_seat_still, step.cluster) == 8, "crew_seat_still.step.cluster is at 8");
_Static_assert(offsetof(crew_seat_still, step.epoch) == 12, "crew_seat_still.step.epoch is at 12");
_Static_assert(offsetof(crew_seat_still, asked) == 16, "crew_seat_still.asked is at 16");
_Static_assert(offsetof(crew_seat_still, until_us) == 24, "crew_seat_still.until_us is at 24");
_Static_assert(offsetof(crew_seat_still, state) == 32, "crew_seat_still.state is at 32");
_Static_assert(offsetof(crew_seat_still, reserved) == 33, "crew_seat_still.reserved is at 33");

_Static_assert(sizeof(crew_seat_ended) == 48, "crew_seat_ended is 48 bytes");
_Static_assert(offsetof(crew_seat_ended, run) == 0, "crew_seat_ended.run is at 0");
_Static_assert(offsetof(crew_seat_ended, asked) == 8, "crew_seat_ended.asked is at 8");
_Static_assert(offsetof(crew_seat_ended, account) == 16, "crew_seat_ended.account is at 16");
_Static_assert(offsetof(crew_seat_ended, resets_us) == 24, "crew_seat_ended.resets_us is at 24");
_Static_assert(offsetof(crew_seat_ended, tokens) == 32, "crew_seat_ended.tokens is at 32");
_Static_assert(offsetof(crew_seat_ended, seconds) == 40, "crew_seat_ended.seconds is at 40");
_Static_assert(offsetof(crew_seat_ended, verdict) == 44, "crew_seat_ended.verdict is at 44");
_Static_assert(offsetof(crew_seat_ended, item_end) == 45, "crew_seat_ended.item_end is at 45");
_Static_assert(offsetof(crew_seat_ended, worst_origin) == 46, "crew_seat_ended.worst_origin is at 46");
_Static_assert(offsetof(crew_seat_ended, resting) == 47, "crew_seat_ended.resting is at 47");

extern const ev_entry crew_role_set_entry;
extern const ev_entry crew_seat_asked_entry;
extern const ev_entry crew_seat_given_entry;
extern const ev_entry crew_seat_waits_entry;
extern const ev_entry crew_seat_still_entry;
extern const ev_entry crew_seat_ended_entry;

#endif
