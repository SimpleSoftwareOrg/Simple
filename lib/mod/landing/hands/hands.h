#ifndef LIB_MOD_LANDING_HANDS_HANDS_H
#define LIB_MOD_LANDING_HANDS_HANDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/landask/landask.h"
#include "lib/fmt/landorder/landorder.h"
#include "lib/fmt/landquestion/landquestion.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/landing/catalog/landing_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum { HANDS_CHANGES = 256, HANDS_QUESTIONS = 64, HANDS_ORDERS = 48, HANDS_FITS = 16, HANDS_PROJECTS = 32, HANDS_YESES = 4, HANDS_STACK = 16 };

enum { HANDS_WAITING_YESES = 4, HANDS_LATE = 48 };

enum { HANDS_FIT_MOST_MS = 600000, HANDS_MOVE_MOST_MS = 300000, HANDS_WRITE_MOST_S = 300, HANDS_LOOK_S = 600, HANDS_HANGS_S = 1200 };

enum { HANDS_WAIT_LEAST_S = 10, HANDS_WAIT_MOST_S = 600, HANDS_STARTS_MOST = 4, HANDS_ENDS_MOST = 2 };

enum { HANDS_REPOSITORY_BYTES = 256, HANDS_BUILD_NAME_BYTES = 64, HANDS_BUILD_TEXT_BYTES = 8192, HANDS_NAME_BYTES = 65 };

enum {
    HANDS_BIND_OFFERED = 0,
    HANDS_BIND_AGREED,
    HANDS_BIND_ANSWERED,
    HANDS_BIND_LEFT,
    HANDS_BIND_ASKED,
    HANDS_BIND_FIT_WANTED,
    HANDS_BIND_OPENED,
    HANDS_BIND_RUN_OVER,
    HANDS_BIND_FITTED,
    HANDS_BIND_SAID,
    HANDS_BIND_BLOB_PART,
    HANDS_BIND_BLOB_CLOSE,
    HANDS_BIND_BLOB_STORED,
    HANDS_BIND_START_WANTED,
    HANDS_BIND_OUTPUT_STORED,
    HANDS_BIND_EXITED,
    HANDS_BIND_KILLED,
    HANDS_BIND_TIMED_OUT,
    HANDS_BIND_UNKNOWN,
    HANDS_BIND_START_REFUSED,
    HANDS_BIND_CLOCK_TICK,
    HANDS_BIND_CLOCK_WAKE,
    HANDS_BIND_COUNT
};

typedef enum { HANDS_FREE = 0, HANDS_IS_NEW, HANDS_IS_WRITTEN, HANDS_WAITS, HANDS_RUNS, HANDS_HAS_ENDED } hands_state_word;

typedef enum { HANDS_FIT = 1, HANDS_MOVE } hands_form;

typedef struct hands_project {
    uint32_t project;
    uint32_t reserved;
    uint64_t memory_limit_bytes;
    char repository[HANDS_REPOSITORY_BYTES];
    char build_name[HANDS_BUILD_NAME_BYTES];
} hands_project;

typedef struct hands_projects {
    hands_project rows[HANDS_PROJECTS];
} hands_projects;

typedef struct hands_yes {
    landing_key run;
    landing_key settled;
    uint64_t seq;
    uint32_t person;
    uint8_t kind;
    uint8_t class;
    uint8_t reserved[2];
} hands_yes;

typedef struct hands_change {
    hands_yes yeses[HANDS_YESES];
    hands_yes waiting[HANDS_WAITING_YESES];
    uint8_t commit[LANDING_DIGEST_BYTES];
    uint32_t change;
    uint32_t version;
    uint32_t project;
    uint32_t id_bytes;
} hands_change;

typedef struct hands_question {
    uint8_t key[LANDING_DIGEST_BYTES];
    uint8_t question[LANDING_DIGEST_BYTES];
    uint32_t build;
    uint32_t project;
    uint32_t limit_ms;
    uint32_t not_machines;
    uint32_t text_bytes;
    uint32_t fresh;
    char text[LANDING_QUESTION_BYTES_MOST];
} hands_question;

typedef struct hands_named {
    uint32_t change;
    uint32_t version;
} hands_named;

typedef struct hands_order {
    uint64_t order;
    uint64_t run_id;
    uint8_t digest[LANDING_DIGEST_BYTES];
    uint8_t output[LANDING_DIGEST_BYTES];
    uint8_t from_commit[LANDING_DIGEST_BYTES];
    uint8_t to_commit[LANDING_DIGEST_BYTES];
    uint8_t to_tree[LANDING_DIGEST_BYTES];
    uint32_t project;
    uint32_t on_landing;
    uint32_t takes_back;
    uint32_t attempt;
    uint32_t text_bytes;
    uint32_t output_bytes;
    uint32_t chunks;
    uint32_t tries;
    uint32_t until_s;
    uint8_t state;
    uint8_t form;
    uint8_t what;
    uint8_t id_bytes;
    uint32_t count;
    uint32_t seen_at_s;
    hands_named named[HANDS_STACK];
} hands_order;

typedef struct hands_late {
    uint64_t order;
    hands_named named;
    uint32_t on_landing;
    uint32_t takes_back;
    uint8_t count;
    uint8_t id_bytes;
    uint8_t reserved[6];
} hands_late;

typedef struct hands_desk {
    uint64_t starts;
    uint32_t wake_s;
    uint32_t reserved;
    hands_order orders[HANDS_ORDERS];
    hands_late late[HANDS_LATE];
} hands_desk;

typedef struct hands_book {
    hands_desk desk;
    hands_change changes[HANDS_CHANGES];
    hands_question questions[HANDS_QUESTIONS];
} hands_book;

typedef struct hands_state {
    hands_book book;
    hands_projects projects;
} hands_state;

typedef struct hands_scratch {
    hands_desk after;
    hands_order told;
    landorder order;
    landquestion asked;
    buildask_order build;
    char names[HANDS_STACK][HANDS_NAME_BYTES];
    char from[HANDS_NAME_BYTES];
    char into[HANDS_NAME_BYTES];
    char question[HANDS_NAME_BYTES];
    char build_text[HANDS_BUILD_TEXT_BYTES];
    char text[LANDORDER_STORE_BYTES];
    unsigned char tail[LANDING_PATHS_BYTES_MOST * 2];
} hands_scratch;

typedef struct hands_build {
    const hands_question *question;
    const hands_project *project;
} hands_build;

extern const ev_module hands_module;
extern const clockwake_probe hands_clock_probe;

const hands_order *hands_find(const hands_desk *desk, uint64_t order);
const hands_change *hands_change_of(const hands_book *book, uint32_t change);
const hands_question *hands_question_of(const hands_book *book, uint32_t build);
uint64_t hands_run_id(const hands_order *row);
clockwake_need hands_need(const hands_desk *desk, int64_t time_us);
bool hands_build_order(const hands_build *from, hands_scratch *scratch, core_str_t *text);

_Static_assert(sizeof(hands_project) == 336, "a project has no hidden bytes");
_Static_assert(sizeof(hands_yes) == 48, "a yes has no hidden bytes");
_Static_assert(sizeof(hands_change) == 432, "a change has no hidden bytes");
_Static_assert(sizeof(hands_question) == 1112, "a question has no hidden bytes");
_Static_assert(sizeof(hands_order) == 352, "an order has no hidden bytes");
_Static_assert(sizeof(hands_late) == 32, "a late row has no hidden bytes");
_Static_assert(sizeof(hands_desk) == 16 + HANDS_ORDERS * sizeof(hands_order) + HANDS_LATE * sizeof(hands_late), "a desk has no hidden bytes");

#endif
