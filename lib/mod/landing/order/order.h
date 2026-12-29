#ifndef LIB_MOD_LANDING_ORDER_ORDER_H
#define LIB_MOD_LANDING_ORDER_ORDER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/landproof/landproof.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/landask/landask.h"
#include "lib/fmt/landquestion/landquestion.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/landing/landing_projects.h"
#include "lib/view/landing/landing_seats.h"

enum { ORDER_CHANGES = INTAKE_CHANGES, ORDER_CHECKS = 256 };

enum { ORDER_WAIT_LEAST_S = 10, ORDER_WAIT_MOST_S = 600, ORDER_BUILD_SPARE_S = 900 };

enum { ORDER_FIT_MOST_S = 3000, ORDER_HOSTED_MOST_S = 7200, ORDER_LOOK_S = 60 };

enum { ORDER_FAILURES_MOST = 3, ORDER_MOVES_MOST = 5, ORDER_LOST_MOST = 2 };

enum { ORDER_REDS_MOST = LANDING_REDS_MOST };

enum { ORDER_NAME_BYTES = LANDING_DIGEST_BYTES * 2 + 5, ORDER_BUILD_TEXT_BYTES = 8192, ORDER_GONE_BYTES = 65536 };

enum {
    ORDER_BIND_OFFERED = 0,
    ORDER_BIND_WISHED,
    ORDER_BIND_ANSWERED,
    ORDER_BIND_JOINED,
    ORDER_BIND_HELD,
    ORDER_BIND_LEFT,
    ORDER_BIND_FIT_WANTED,
    ORDER_BIND_FITTED,
    ORDER_BIND_CHECK_NAMED,
    ORDER_BIND_ASKED,
    ORDER_BIND_ANSWER_CAME,
    ORDER_BIND_LISTED,
    ORDER_BIND_TOLD,
    ORDER_BIND_DROPPED,
    ORDER_BIND_OPENED,
    ORDER_BIND_SAID,
    ORDER_BIND_LANDED,
    ORDER_BIND_MOVED_OUTSIDE,
    ORDER_BIND_DOOR,
    ORDER_BIND_CLOCK_TICK,
    ORDER_BIND_CLOCK_WAKE,
    ORDER_BIND_COUNT
};

typedef enum { ORDER_RESTS = 0, ORDER_LISTS, ORDER_BUILDS, ORDER_COMMITS, ORDER_HOSTED, ORDER_MOVES } order_stage;

typedef struct order_change {
    uint64_t tried;
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t project;
    uint32_t seat;
    uint32_t reserved;
    uint8_t class;
    uint8_t held;
    uint8_t guard;
    uint8_t reserved_more;
} order_change;

typedef struct order_try {
    uint64_t began;
    uint64_t wanted;
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t key[LANDING_DIGEST_BYTES];
    uint8_t question[LANDING_DIGEST_BYTES];
    uint8_t answer[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t build;
    uint32_t proven;
    uint32_t until_s;
    uint32_t wait_s;
    uint32_t text_bytes;
    uint32_t answer_bytes;
    uint32_t landing;
    uint32_t reserved_more;
    uint8_t stage;
    uint8_t out;
    uint8_t failures;
    uint8_t moves;
    uint8_t unproven;
    uint8_t others_answer;
    uint8_t reserved[2];
    char text[LANDING_QUESTION_BYTES_MOST];
} order_try;

typedef struct order_line {
    uint64_t since;
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint8_t tree[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t landing;
    uint32_t doors;
    uint8_t id_bytes;
    uint8_t lost;
    uint8_t misses_latest;
    uint8_t reserved[5];
    uint32_t gap_s;
    order_try now;
} order_line;

typedef struct order_check {
    uint64_t key;
    uint32_t check;
    uint32_t project;
} order_check;

typedef struct order_book {
    uint32_t newest_build;
    uint32_t newest_attempt;
    uint32_t newest_check;
    uint32_t wake_s;
    order_line lines[ORDER_PROJECTS];
    order_change changes[ORDER_CHANGES];
    order_check checks[ORDER_CHECKS];
} order_book;

typedef struct order_state {
    order_book book;
    order_projects projects;
} order_state;

typedef struct order_reds {
    landing_red rows[ORDER_REDS_MOST];
    core_str_t first;
    uint32_t named;
    uint32_t count;
} order_reds;

typedef struct order_scratch {
    order_book after;
    order_reds reds;
    landing_listed listed;
    landquestion question;
    landask_lists lists;
    buildask_order build;
    buildask_answer answer;
    buildask_answer struck;
    landproof proof;
    char names[2][ORDER_NAME_BYTES];
    char text[LANDQUESTION_TEXT_BYTES];
    char build_text[2][ORDER_BUILD_TEXT_BYTES];
    char gone[ORDER_GONE_BYTES];
} order_scratch;

typedef struct order_seen {
    const order_book *book;
    const intake_book *intake;
    const order_projects *projects;
    const hands_projects *homes;
    int64_t time_us;
} order_seen;

typedef enum {
    ORDER_DOES_NOTHING = 0,
    ORDER_DROPS,
    ORDER_ASKS_LISTS,
    ORDER_ASKS_BUILD,
    ORDER_TELLS_SILENCE,
    ORDER_WANTS_COMMIT,
    ORDER_ASKS_HOSTED,
    ORDER_OPENS,
    ORDER_GIVES_BACK,
    ORDER_SENDS_AWAY,
    ORDER_SHUTS,
    ORDER_TURNS_THE_DOOR
} order_act;

extern const ev_module order_module;
extern const clockwake_probe order_clock_probe;

__attribute__((warn_unused_result)) const order_line *order_line_of(const order_book *book, uint32_t project);
__attribute__((warn_unused_result)) const order_change *order_change_of(const order_book *book, uint32_t change);
__attribute__((warn_unused_result)) const order_change *order_front(const order_book *book, uint32_t project);
__attribute__((warn_unused_result)) order_act order_next(const order_seen *seen, const order_line *line);
__attribute__((warn_unused_result)) clockwake_need order_need(const order_seen *seen);

_Static_assert(sizeof(order_change) == 64, "a change has no hidden bytes");
_Static_assert(sizeof(order_try) == 1248, "a try has no hidden bytes");
_Static_assert(sizeof(order_line) == 1344, "a line has no hidden bytes");
_Static_assert(sizeof(order_check) == 16, "a check has no hidden bytes");

#endif
