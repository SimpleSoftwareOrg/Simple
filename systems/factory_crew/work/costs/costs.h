#ifndef SYSTEMS_FACTORY_CREW_WORK_COSTS_COSTS_H
#define SYSTEMS_FACTORY_CREW_WORK_COSTS_COSTS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

enum {
    COSTS_GOALS = 128,
    COSTS_RUNS = 256,
    COSTS_PERSONS = 64,
    COSTS_DAYS = 31,
    COSTS_WINDOWS = 64,
    COSTS_TALKS = 64,
    COSTS_BILLS = 64,
    COSTS_BILL_ASKS = 64,
    COSTS_ANSWERS_SEEN = 512,
    COSTS_BATCH_MOST = 64,
    COSTS_EMIT_MOST = 64,
    COSTS_GOAL_OVER_NUM = 3,
    COSTS_GOAL_OVER_DEN = 2,
    COSTS_RESET_MOVED_S = 3600,
    COSTS_MONTH_UNKNOWN = 0
};

static const uint32_t COSTS_DAY_UNKNOWN = UINT32_MAX;

typedef struct costs_tokens {
    uint64_t fresh;
    uint64_t cache_read;
    uint64_t cache_write_short;
    uint64_t cache_write_long;
    uint64_t out;
    uint64_t ended_total;
} costs_tokens;

enum {
    COSTS_OVER_FRESH = 1,
    COSTS_OVER_CACHE_READ = 2,
    COSTS_OVER_CACHE_WRITE_SHORT = 4,
    COSTS_OVER_CACHE_WRITE_LONG = 8,
    COSTS_OVER_OUT = 16,
    COSTS_OVER_ENDED = 32,
    COSTS_OVER_PRICE = 64,
    COSTS_OVER_MONEY = 128,
    COSTS_OVER_SHARE = 256
};

typedef struct costs_figures {
    costs_tokens tokens;
    uint64_t list_price;
    uint64_t money_paid;
    uint64_t share_ppm;
    uint32_t runs;
    uint32_t unknown_price_runs;
    uint32_t unknown_money_runs;
    uint32_t unknown_share_runs;
    uint8_t known;
    uint8_t ended_tokens_known;
    uint8_t reserved[6];
} costs_figures;

typedef struct costs_figures_high {
    uint64_t fresh;
    uint64_t cache_read;
    uint64_t cache_write_short;
    uint64_t cache_write_long;
    uint64_t out;
    uint64_t ended_total;
    uint64_t list_price;
    uint64_t money_paid;
    uint64_t share_ppm;
    uint16_t overflow;
    uint8_t reserved[6];
} costs_figures_high;

typedef struct costs_run {
    uint64_t run;
    uint64_t item;
    uint64_t goal;
    uint64_t account;
    uint64_t person;
    uint64_t purse;
    uint64_t pending_mask;
    costs_figures figures;
    uint32_t day;
    uint8_t job;
    uint8_t ended;
    uint8_t is_talk;
    uint8_t money_whole;
    uint8_t money_overflow;
    uint8_t share_missing;
    uint8_t limit_group;
    uint8_t reserved;
} costs_run;

typedef struct costs_goal {
    uint64_t goal;
    uint64_t since;
    uint64_t touched;
    uint64_t person;
    uint64_t used_ppm;
    uint64_t used_ppm_high;
    uint32_t price_ppm;
    uint32_t unknown_price_runs;
    uint8_t priced;
    uint8_t over;
    uint8_t used_overflow;
    uint8_t reserved[5];
} costs_goal;

typedef struct costs_window_key {
    uint64_t account;
    uint8_t window;
    uint8_t limit_group;
    uint8_t reserved[6];
} costs_window_key;

typedef struct costs_window {
    uint64_t account;
    int64_t last_resets_us;
    uint64_t not_explained_ppm;
    sharesplit_book split;
    uint32_t before_ppm;
    uint32_t highest_ppm;
    uint32_t runs_without_price;
    uint8_t window;
    uint8_t limit_group;
    uint8_t has_before;
    uint8_t reserved;
} costs_window;

typedef struct costs_day_slot {
    costs_figures figures;
    costs_figures_high high;
    uint32_t day;
    uint8_t used;
    uint8_t reserved[3];
} costs_day_slot;

typedef struct costs_person {
    uint64_t person;
    costs_day_slot days[COSTS_DAYS];
} costs_person;

typedef struct costs_talk {
    uint64_t talk;
    uint64_t since;
    uint64_t touched;
    uint64_t person;
    costs_figures figures;
    costs_figures_high high;
} costs_talk;

typedef struct costs_bill {
    uint64_t purse;
    uint64_t amount;
    uint32_t year_month;
    uint32_t count;
    uint8_t used;
    uint8_t overflow;
    uint8_t reserved[6];
} costs_bill;

typedef struct costs_bill_ask {
    uint64_t seq;
    int64_t until_us;
} costs_bill_ask;

typedef struct costs_answer_seen {
    uint64_t purse;
    uint64_t run;
    uint64_t answer;
} costs_answer_seen;

typedef struct costs_work {
    sharesplit_run runs[COSTS_BATCH_MOST];
    sharesplit_part parts[COSTS_BATCH_MOST];
    uint16_t indices[COSTS_BATCH_MOST];
} costs_work;

typedef struct costs_book {
    costs_goal goals[COSTS_GOALS];
    costs_run runs[COSTS_RUNS];
    costs_window windows[COSTS_WINDOWS];
    costs_person persons[COSTS_PERSONS];
    costs_talk talks[COSTS_TALKS];
    costs_bill bills[COSTS_BILLS];
    costs_bill_ask bill_asks[COSTS_BILL_ASKS];
    costs_answer_seen seen_answers[COSTS_ANSWERS_SEEN];
    costs_work work;
    uint32_t run_next;
    uint32_t bill_ask_next;
    uint32_t answer_next;
    uint32_t dropped_goals;
    uint32_t dropped_windows;
    uint32_t dropped_persons;
    uint32_t dropped_bills;
    uint32_t refused_splits;
    uint32_t overflow_pending;
    uint32_t bad_amounts;
    uint32_t reserved[2];
} costs_book;

typedef struct costs_state {
    costs_book book;
} costs_state;

typedef struct costs_run_view {
    uint64_t run;
    uint64_t item;
    uint64_t goal;
    uint64_t account;
    uint64_t person;
    costs_tokens tokens;
    uint64_t list_price;
    uint64_t money_paid;
    uint32_t share_ppm;
    uint32_t day;
    uint8_t known;
    uint8_t ended_tokens_known;
    uint8_t ended;
    uint8_t is_talk;
    uint8_t money_whole;
    uint8_t share_missing;
    uint8_t reserved[2];
} costs_run_view;

typedef struct costs_figures_view {
    costs_tokens tokens;
    uint64_t list_price;
    uint64_t money_paid;
    uint64_t share_ppm;
    uint32_t runs;
    uint32_t unknown_price_runs;
    uint32_t unknown_money_runs;
    uint32_t unknown_share_runs;
    uint8_t known;
    uint8_t ended_tokens_known;
    uint8_t reserved[6];
} costs_figures_view;

_Static_assert(sizeof(costs_tokens) == 48, "tokens are 48 bytes");
_Static_assert(sizeof(costs_figures) == 96, "figures are 96 bytes");
_Static_assert(sizeof(costs_figures_high) == 80, "figures high are 80 bytes");
_Static_assert(sizeof(costs_run) == 168, "a run is 168 bytes");
_Static_assert(sizeof(costs_goal) == 64, "a goal is 64 bytes");
_Static_assert(sizeof(costs_window) == 368, "a window is 368 bytes");
_Static_assert(sizeof(costs_day_slot) == 184, "a day slot is 184 bytes");
_Static_assert(sizeof(costs_person) == 5712, "a person is 5712 bytes");
_Static_assert(sizeof(costs_talk) == 208, "a talk is 208 bytes");
_Static_assert(sizeof(costs_bill) == 32, "a bill is 32 bytes");

extern const ev_module costs_module;

__attribute__((warn_unused_result)) const costs_run *costs_find_run(const costs_book *book, uint64_t run);
__attribute__((warn_unused_result)) bool costs_run_view_of(const costs_book *book, uint64_t run, costs_run_view *out);
__attribute__((warn_unused_result)) const costs_goal *costs_find_goal(const costs_book *book, uint64_t goal);
__attribute__((warn_unused_result)) bool costs_goal_waits(const costs_book *book, uint64_t goal);
__attribute__((warn_unused_result)) const costs_window *costs_find_window(const costs_book *book, costs_window_key key);
__attribute__((warn_unused_result)) uint64_t costs_not_explained_ppm(const costs_book *book, costs_window_key key);
__attribute__((warn_unused_result)) bool costs_person_day_of(const costs_book *book, uint64_t person, uint32_t day, costs_figures_view *out);
__attribute__((warn_unused_result)) bool costs_talk_of(const costs_book *book, uint64_t talk, costs_figures_view *out);
__attribute__((warn_unused_result)) uint64_t costs_bill_of(const costs_book *book, uint64_t purse, uint32_t year_month);
__attribute__((warn_unused_result)) uint32_t costs_day_from_us(int64_t time_us);
__attribute__((warn_unused_result)) uint32_t costs_month_from_us(int64_t time_us);

#endif
