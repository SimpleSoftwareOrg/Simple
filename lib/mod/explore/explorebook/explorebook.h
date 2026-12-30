#ifndef LIB_MOD_EXPLORE_EXPLOREBOOK_EXPLOREBOOK_H
#define LIB_MOD_EXPLORE_EXPLOREBOOK_EXPLOREBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/explore/catalog/explore_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    EXPLOREBOOK_MAX_CASES = 64,
    EXPLOREBOOK_MAX_CAUSES = 256,
    EXPLOREBOOK_MAX_RULES = 256,
    EXPLOREBOOK_MAX_WAITS = 64,
    EXPLOREBOOK_MAX_VERSIONS = 1024,
    EXPLOREBOOK_MAX_TARGETS = 1024,
    EXPLOREBOOK_COVERAGE_BYTES = 128,
    EXPLOREBOOK_WORD_BITS = 64,
    EXPLOREBOOK_RULE_WORDS = EXPLOREBOOK_MAX_RULES / EXPLOREBOOK_WORD_BITS,
    EXPLOREBOOK_DEFAULT_LIMIT = 20,
    EXPLOREBOOK_RULE_LIVE_JUDGED = 1000,
    EXPLOREBOOK_PER_STEP = 64,
    EXPLOREBOOK_SEEN_FIRST = 10,
    EXPLOREBOOK_SEEN_SECOND = 100,
    EXPLOREBOOK_SEEN_THIRD = 1000,
    EXPLOREBOOK_DAY_S = 86400,
    EXPLOREBOOK_MICROS_PER_S = 1000000
};

enum {
    EXPLOREBOOK_BIND_TARGET = 0,
    EXPLOREBOOK_BIND_JUDGED = 1,
    EXPLOREBOOK_BIND_FOUND = 2,
    EXPLOREBOOK_BIND_CHECKED = 3,
    EXPLOREBOOK_BIND_CASE_OPENED = 4,
    EXPLOREBOOK_BIND_CASE_SEEN = 5,
    EXPLOREBOOK_BIND_CASE_CLOSED = 6,
    EXPLOREBOOK_BIND_RULE_CHANGED = 7,
    EXPLOREBOOK_BIND_PAUSED = 8,
    EXPLOREBOOK_BIND_LIMIT_SET = 9,
    EXPLOREBOOK_BIND_FOUND_AGAIN = 10,
    EXPLOREBOOK_BIND_RULE_NAMED = 11,
    EXPLOREBOOK_BIND_RULE_SAID = 12,
    EXPLOREBOOK_BIND_SWITCHED = 13,
    EXPLOREBOOK_BIND_REFUSED = 14,
    EXPLOREBOOK_BIND_CLOCK_TICK = 15,
    EXPLOREBOOK_BIND_CLOCK_WAKE = 16,
    EXPLOREBOOK_BIND_COUNT = 17
};

typedef enum explorebook_list_reason {
    EXPLOREBOOK_LIST_YES = 0,
    EXPLOREBOOK_LIST_PAUSED,
    EXPLOREBOOK_LIST_VERSION_UNKNOWN,
    EXPLOREBOOK_LIST_VERSION_OFF,
    EXPLOREBOOK_LIST_ALREADY_WAITING,
    EXPLOREBOOK_LIST_ALREADY_OPEN,
    EXPLOREBOOK_LIST_HAS_CHECKED,
    EXPLOREBOOK_LIST_QUIET,
    EXPLOREBOOK_LIST_FULL
} explorebook_list_reason;

typedef struct explorebook_rule_ref {
    uint64_t rule_part;
    uint32_t target;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t reserved;
} explorebook_rule_ref;

typedef struct explorebook_list_ask {
    uint64_t version;
    uint64_t cause;
    uint32_t target;
    uint32_t reserved;
} explorebook_list_ask;

typedef struct explorebook_target_row {
    uint64_t sim_case;
    uint32_t target;
    uint32_t project;
    uint16_t name_bytes;
    uint8_t kind;
    uint8_t person_paused;
    uint8_t sim_paused;
    uint8_t used;
    uint8_t reserved[2];
    char name[EXPLORE_NAME_MOST];
} explorebook_target_row;

typedef struct explorebook_version_row {
    uint64_t version;
    uint64_t good_version;
    uint64_t app_first;
    uint64_t screens_first;
    uint32_t target;
    uint8_t is_on;
    uint8_t live;
    uint8_t has_screen;
    uint8_t used;
    uint64_t trial_finds[EXPLOREBOOK_RULE_WORDS];
} explorebook_version_row;

typedef struct explorebook_rule_row {
    uint64_t rule_part;
    uint64_t good_judged;
    uint64_t found_on_live_find;
    uint64_t trial_find;
    uint64_t named_seq;
    uint64_t named_app_first;
    uint64_t named_screens_first;
    uint32_t target;
    uint16_t rule_number;
    uint8_t rule_family;
    uint8_t state;
    uint8_t found_on_live;
    uint8_t not_counted;
    uint8_t named_has_screen;
    uint8_t named_ended;
    uint8_t used;
    uint8_t reserved[3];
} explorebook_rule_row;

typedef struct explorebook_cause_row {
    uint64_t cause;
    uint64_t last_seen_seq;
    uint64_t last_find_seq;
    uint64_t last_find_version;
    int64_t last_find_us;
    uint64_t last_case;
    uint64_t close_app_first;
    uint64_t close_screens_first;
    uint64_t checked_seq;
    uint8_t checked_digest[EXPLORE_DIGEST_BYTES];
    uint32_t checked_bytes;
    uint32_t checked_steps;
    uint32_t find_steps;
    uint32_t count;
    uint32_t target;
    uint32_t rule_index;
    uint32_t case_base;
    uint32_t reserved_word;
    uint16_t find_rule_bytes;
    uint8_t reserved_pad[2];
    uint8_t checked_runs;
    uint8_t checked_came_back;
    uint8_t checked_finished;
    uint8_t has_checked;
    uint8_t has_closed;
    uint8_t quiet;
    uint8_t seen_tier;
    uint8_t find_way;
    uint8_t used;
    uint8_t has_wait;
    uint8_t has_open;
    uint8_t reserved;
    char find_rule[EXPLORE_RULE_MOST];
} explorebook_cause_row;

typedef struct explorebook_case_row {
    uint64_t case_number;
    uint64_t cause;
    uint64_t version;
    uint32_t target;
    uint32_t project;
    uint32_t cause_index;
    uint32_t rule_index;
    uint8_t about;
    uint8_t used;
    uint8_t reserved[2];
} explorebook_case_row;

typedef struct explorebook_wait_row {
    uint64_t find;
    uint64_t cause;
    uint64_t version;
    int64_t find_us;
    uint64_t order_seq;
    uint32_t target;
    uint32_t steps;
    uint32_t cause_index;
    uint32_t rule_index;
    uint16_t rule_bytes;
    uint8_t way;
    uint8_t used;
    char rule_text[EXPLORE_RULE_MOST];
} explorebook_wait_row;

typedef struct explorebook_book {
    explorebook_target_row targets[EXPLOREBOOK_MAX_TARGETS];
    explorebook_version_row versions[EXPLOREBOOK_MAX_VERSIONS];
    explorebook_rule_row rules[EXPLOREBOOK_MAX_RULES];
    explorebook_cause_row causes[EXPLOREBOOK_MAX_CAUSES];
    explorebook_case_row cases[EXPLOREBOOK_MAX_CASES];
    explorebook_wait_row waits[EXPLOREBOOK_MAX_WAITS];
    uint8_t coverage[EXPLOREBOOK_MAX_TARGETS][EXPLOREBOOK_COVERAGE_BYTES];
    uint32_t limit;
    uint32_t cases_since_limit;
    uint32_t wake_s;
    uint32_t refused_count;
    uint8_t all_off;
    uint8_t limit_paused;
    uint8_t initialized;
    uint8_t last_refused_reason;
} explorebook_book;

typedef struct explorebook_state {
    explorebook_book book;
} explorebook_state;

typedef struct explorebook_scratch {
    explorebook_book after;
    unsigned char tail[EXPLORE_NAME_MOST + EXPLORE_RULE_MOST];
    uint8_t reserved[4];
} explorebook_scratch;

extern const ev_module explorebook_module;
extern const clockwake_probe explorebook_clock_probe;

void explorebook_state_init(explorebook_state *state);
__attribute__((warn_unused_result)) bool explorebook_target_is_on(const explorebook_book *book, uint32_t target);
__attribute__((warn_unused_result)) bool explorebook_version_is_on(const explorebook_book *book, uint64_t version);
__attribute__((warn_unused_result)) const explorebook_target_row *explorebook_find_target(const explorebook_book *book, uint32_t target);
__attribute__((warn_unused_result)) const explorebook_version_row *explorebook_find_version(const explorebook_book *book, uint64_t version);
__attribute__((warn_unused_result)) const explorebook_rule_row *explorebook_find_rule(const explorebook_book *book, const explorebook_rule_ref *ref);
__attribute__((warn_unused_result)) const explorebook_cause_row *explorebook_find_cause(const explorebook_book *book, uint64_t cause);
__attribute__((warn_unused_result)) const explorebook_case_row *explorebook_find_open_case(const explorebook_book *book, uint64_t case_number);
__attribute__((warn_unused_result)) const explorebook_wait_row *explorebook_find_wait_by_find(const explorebook_book *book, uint64_t find);
__attribute__((warn_unused_result)) const explorebook_wait_row *explorebook_find_wait_by_cause(const explorebook_book *book, uint64_t cause);
__attribute__((warn_unused_result)) uint8_t explorebook_rule_status(const explorebook_book *book, const explorebook_rule_ref *ref);
__attribute__((warn_unused_result)) bool explorebook_would_list(const explorebook_book *book, const explorebook_list_ask *ask,
                                                                explorebook_list_reason *reason);
__attribute__((warn_unused_result)) clockwake_need explorebook_need(const explorebook_book *book, int64_t time_us);

#endif
