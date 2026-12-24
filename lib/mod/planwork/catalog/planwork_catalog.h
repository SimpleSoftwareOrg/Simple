#ifndef LIB_MOD_PLANWORK_CATALOG_PLANWORK_CATALOG_H
#define LIB_MOD_PLANWORK_CATALOG_PLANWORK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    PLANWORK_DIGEST_BYTES = 32,
    PLANWORK_WALL_MOST_MS = 604800000,
    PLANWORK_ASKER_FIRST = 1,
    PLANWORK_ASKER_LAST = 65534,
    PLANWORK_NODE_ALL = 65535,
    PLANWORK_FREE_AT_NOT_KNOWN = -1,
    PLANWORK_DAY_ROWS_MOST = 10,
    PLANWORK_DAYS_MOST = 366,
    PLANWORK_NAME_MOST = 120
};

static const uint32_t PLANWORK_HOURS_NO_END = UINT32_MAX - 1u;

enum { PLANWORK_PURE = 1, PLANWORK_EXCLUSIVE = 2 };

enum { PLANWORK_NOW = 1, PLANWORK_HIGH = 2, PLANWORK_USUAL = 3, PLANWORK_LATER = 4 };

enum { PLANWORK_STEP = 1, PLANWORK_SESSION = 2 };

enum { PLANWORK_ENDED = 1, PLANWORK_STOPPED = 2, PLANWORK_DROPPED = 3, PLANWORK_REFUSED = 4, PLANWORK_WITHDRAWN = 5 };

enum {
    PLANWORK_REASON_NONE = 0,
    PLANWORK_REASON_NEVER_FITS = 1,
    PLANWORK_REASON_NO_SUCH_MARK = 2,
    PLANWORK_REASON_TOO_MANY_WAITING = 3,
    PLANWORK_REASON_MEMORY = 4,
    PLANWORK_REASON_SPACE = 5
};

enum { PLANWORK_CAUSE_LAST = 7 };

enum { PLANWORK_MEMORY = 1, PLANWORK_SPACE = 2, PLANWORK_PROCESSOR = 3, PLANWORK_DISK = 4, PLANWORK_NETWORK = 5 };

enum { PLANWORK_ENOUGH = 1, PLANWORK_SHORT = 2, PLANWORK_FULL_SOON = 3 };

enum {
    PLANWORK_AT_LEAST_PROCESSOR = 1,
    PLANWORK_AT_LEAST_WRITTEN = 2,
    PLANWORK_AT_LEAST_MEMORY = 4,
    PLANWORK_AT_LEAST_ALL = 7
};

enum {
    PLANWORK_HELD_BY_NOTHING = 0,
    PLANWORK_HELD_BY_ACCOUNT = 1,
    PLANWORK_HELD_BY_PERSON = 2,
    PLANWORK_HELD_BY_OTHER_WORK = 3,
    PLANWORK_HELD_BY_MACHINE = 4
};

enum { PLANWORK_SOON = 1, PLANWORK_STOP_AND_ASK = 2, PLANWORK_MAY_NOT_START = 3 };

enum { PLANWORK_NOT_USED = 1, PLANWORK_TOO_LARGE = 2, PLANWORK_NO_SIZE = 3, PLANWORK_TOO_MANY_OPEN = 4 };

typedef struct planwork_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} planwork_key;

typedef struct planwork_work_asked {
    uint64_t own;
    uint64_t after;
    uint64_t kind;
    uint64_t inputs;
    uint64_t input_bytes;
    planwork_key item;
    uint8_t spec_digest[PLANWORK_DIGEST_BYTES];
    uint32_t lines;
    uint32_t wall_limit_ms;
    uint32_t place;
    uint32_t marks;
    uint32_t job_class;
    uint16_t asker;
    uint8_t work_class;
    uint8_t level;
    uint8_t form;
    uint8_t reserved[7];
} planwork_work_asked;

typedef struct planwork_work_answered {
    uint64_t own;
    uint64_t asked;
    uint64_t job;
    planwork_key last_try;
    uint8_t result_digest[PLANWORK_DIGEST_BYTES];
    int32_t code;
    uint16_t asker;
    uint8_t outcome;
    uint8_t reason;
    uint8_t cause;
    uint8_t stops;
    uint8_t reserved[6];
} planwork_work_answered;

typedef struct planwork_work_withdrawn {
    uint64_t own;
    uint16_t asker;
    uint8_t reserved[6];
} planwork_work_withdrawn;

typedef struct planwork_job_shared {
    uint64_t own;
    planwork_key item;
    uint16_t asker;
    uint8_t reserved[6];
} planwork_job_shared;

typedef struct planwork_limits_set {
    uint64_t ceiling_memory_bytes;
    uint64_t reserve_memory_bytes;
    uint64_t reserve_disk_bytes;
    uint32_t reserve_cpu_milli;
    uint32_t idle_cpu_milli;
    uint32_t person;
    uint16_t node;
    uint8_t heavy_writers;
    uint8_t reserved[9];
} planwork_limits_set;

typedef struct planwork_capacity_judged {
    uint32_t booked_milli;
    uint32_t mean_wait_ms;
    uint32_t hours_left;
    uint32_t waiting_jobs;
    uint16_t node;
    uint8_t dimension;
    uint8_t verdict;
    uint8_t reserved[4];
} planwork_capacity_judged;

typedef struct planwork_work_used {
    uint64_t job;
    planwork_key item;
    uint64_t processor_ms;
    uint64_t written_bytes;
    uint64_t memory_mib_s;
    uint16_t parts;
    uint8_t at_least;
    uint8_t reserved[5];
} planwork_work_used;

typedef struct planwork_work_waits {
    planwork_key item;
    int64_t account_free_at_s;
    uint32_t runs_left;
    uint32_t job_class;
    uint32_t place;
    uint8_t level;
    uint8_t held_by;
    uint8_t open;
    uint8_t reserved;
} planwork_work_waits;

typedef struct planwork_day_row {
    planwork_key item;
    uint32_t start_minute;
    uint32_t end_minute;
    uint32_t runs_left;
    uint8_t held_by;
    uint8_t reserved[3];
} planwork_day_row;

typedef struct planwork_day_planned {
    uint32_t day;
    uint8_t count;
    uint8_t reserved[11];
} planwork_day_planned;

typedef struct planwork_piece_opened {
    planwork_key item;
    uint32_t lines;
    uint16_t days;
    uint16_t name_bytes;
    uint32_t person;
    uint8_t reserved[4];
} planwork_piece_opened;

typedef struct planwork_piece_used {
    planwork_key item;
    uint64_t job;
} planwork_piece_used;

typedef struct planwork_piece_judged {
    planwork_key item;
    uint8_t verdict;
    uint8_t reason;
    uint8_t reserved[6];
} planwork_piece_judged;

_Static_assert(sizeof(planwork_key) == 16, "planwork_key is 16 bytes");
_Static_assert(sizeof(planwork_work_asked) == 120, "planwork_work_asked is 120 bytes");
_Static_assert(sizeof(planwork_work_answered) == 88, "planwork_work_answered is 88 bytes");
_Static_assert(sizeof(planwork_work_withdrawn) == 16, "planwork_work_withdrawn is 16 bytes");
_Static_assert(sizeof(planwork_job_shared) == 32, "planwork_job_shared is 32 bytes");
_Static_assert(sizeof(planwork_limits_set) == 48, "planwork_limits_set is 48 bytes");
_Static_assert(sizeof(planwork_capacity_judged) == 24, "planwork_capacity_judged is 24 bytes");
_Static_assert(sizeof(planwork_work_used) == 56, "planwork_work_used is 56 bytes");
_Static_assert(sizeof(planwork_work_waits) == 40, "planwork_work_waits is 40 bytes");
_Static_assert(sizeof(planwork_day_row) == 32, "planwork_day_row is 32 bytes");
_Static_assert(sizeof(planwork_day_planned) == 16, "planwork_day_planned is 16 bytes");
_Static_assert(sizeof(planwork_piece_opened) == 32, "planwork_piece_opened is 32 bytes");
_Static_assert(sizeof(planwork_piece_used) == 24, "planwork_piece_used is 24 bytes");
_Static_assert(sizeof(planwork_piece_judged) == 24, "planwork_piece_judged is 24 bytes");

extern const ev_entry planwork_work_asked_entry;
extern const ev_entry planwork_work_answered_entry;
extern const ev_entry planwork_work_withdrawn_entry;
extern const ev_entry planwork_job_shared_entry;
extern const ev_entry planwork_limits_set_entry;
extern const ev_entry planwork_capacity_judged_entry;
extern const ev_entry planwork_work_used_entry;
extern const ev_entry planwork_work_waits_entry;
extern const ev_entry planwork_day_planned_entry;
extern const ev_entry planwork_piece_opened_entry;
extern const ev_entry planwork_piece_used_entry;
extern const ev_entry planwork_piece_judged_entry;
extern const ev_catalog planwork_library;

#endif
