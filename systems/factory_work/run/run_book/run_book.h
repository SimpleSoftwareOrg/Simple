#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BOOK_RUN_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_names/run_names.h"

enum { RUN_LEDGER_ROWS = 64, RUN_LEDGER_ROW_BYTES = 496, RUN_LEDGER_BOOK_BYTES = 31768 };

enum { RUN_HALT_NONE = 0, RUN_HALT_STEPS = 1, RUN_HALT_PERSON = 2 };

enum {
    RUN_PHASE_FREE = 0, RUN_PHASE_PREPARING = 1, RUN_PHASE_RUNNING = 2, RUN_PHASE_HARVESTING = 3, RUN_PHASE_READY = 4,
    RUN_PHASE_PUBLISHING = 5, RUN_PHASE_PUBLISHED = 6, RUN_PHASE_FAILED = 7, RUN_PHASE_DISCARDING = 8, RUN_PHASE_DISCARDED = 9
};

enum {
    RUN_ENDING_NONE = 0, RUN_ENDING_LOST = 1, RUN_ENDING_STOPPED = 2, RUN_ENDING_CRASHED = 3, RUN_ENDING_TIMEOUT = 4,
    RUN_ENDING_QUOTA = 5, RUN_ENDING_FAILED = 6, RUN_ENDING_EMPTY = 7, RUN_ENDING_REFUSED = 8, RUN_ENDING_NOT_STARTED = 9,
    RUN_ENDING_KINDS = 10
};

typedef struct run_ledger_said {
    uint16_t bytes;
    uint16_t commands;
    uint16_t failed;
    uint8_t status;
    uint8_t message;
    uint8_t hash[RUN_SAID_HASH_BYTES];
} run_ledger_said;

typedef struct run_ledger_row {
    uint64_t run_id;
    int64_t asked_us;
    int64_t started_us;
    int64_t ended_us;
    uint64_t tokens[RUN_AGENT_TOKEN_KINDS];
    uint64_t cost_micro;
    uint64_t parent;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint32_t added;
    uint32_t removed;
    uint32_t patch_bytes;
    uint32_t pull;
    int32_t exit_code;
    uint16_t files;
    uint16_t total;
    uint16_t passed;
    uint16_t failed;
    uint8_t phase;
    uint8_t outcome;
    uint8_t cause;
    uint8_t stage;
    uint8_t reason;
    uint8_t verdict;
    uint8_t pull_state;
    uint8_t has_report;
    char base[RUN_CLONE_HEX];
    uint8_t patch[RUN_OUTPUT_HASH_BYTES];
    uint8_t report[RUN_OUTPUT_HASH_BYTES];
    uint8_t merge;
    uint8_t by_hand;
    uint8_t met;
    uint8_t not_met;
    uint8_t not_checked;
    uint8_t refused;
    uint16_t step_limit;
    uint8_t halt;
    uint8_t tries;
    uint16_t title_bytes;
    run_ledger_said said;
    char title[RUN_BRIEF_TITLE_KEPT];
    uint8_t place;
    uint8_t source;
    uint8_t beside;
    uint8_t beside_reserved;
    uint32_t project;
} run_ledger_row;

typedef struct run_ledger_book {
    uint32_t used;
    uint32_t evicted;
    uint32_t limit;
    uint32_t unused;
    int64_t moved_us;
    run_ledger_row rows[RUN_LEDGER_ROWS];
} run_ledger_book;

_Static_assert(sizeof(run_ledger_row) == RUN_LEDGER_ROW_BYTES, "a run ledger row is 496 bytes");
_Static_assert(sizeof(run_ledger_book) == RUN_LEDGER_BOOK_BYTES, "the run ledger book is 31,768 bytes");

__attribute__((warn_unused_result)) uint32_t run_ledger_index(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t run_ledger_places(const run_ledger_book *book);
__attribute__((warn_unused_result)) bool run_ledger_holds_place(const run_ledger_book *book, uint8_t place);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_second(const run_ledger_book *book);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_beside(const run_ledger_book *book);
__attribute__((warn_unused_result)) bool run_ledger_is_beside(const run_ledger_book *book, const run_ledger_row *row);
__attribute__((warn_unused_result)) uint32_t run_ledger_others_at_work(const run_ledger_book *book);
void run_ledger_set_beside(run_ledger_book *book);
__attribute__((warn_unused_result)) bool run_ledger_held(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_in_flight(const run_ledger_row *row);
__attribute__((warn_unused_result)) uint32_t run_ledger_earlier_in_flight(const run_ledger_book *book);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_find(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_newest(const run_ledger_book *book);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_live(const run_ledger_book *book);
__attribute__((warn_unused_result)) uint32_t run_ledger_limit(const run_ledger_book *book);
__attribute__((warn_unused_result)) bool run_ledger_works(const run_ledger_row *row);
__attribute__((warn_unused_result)) uint32_t run_ledger_working(const run_ledger_book *book);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_working_newest(const run_ledger_book *book);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_working_on(const run_ledger_book *book, uint32_t project, uint32_t issue);
__attribute__((warn_unused_result)) uint32_t run_ledger_project(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_can(const run_ledger_row *row, uint8_t verb);
__attribute__((warn_unused_result)) bool run_ledger_never_started(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_went_silent(const run_ledger_row *row);

__attribute__((warn_unused_result)) bool run_ledger_cut_off(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_worth_a_look(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_half_done(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_freed(const run_ledger_row *row);
__attribute__((warn_unused_result)) core_str_t run_ledger_title(const run_ledger_row *row, core_str_t list_text);
__attribute__((warn_unused_result)) bool run_ledger_has_patch(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_may_follow(const run_ledger_row *row);

__attribute__((warn_unused_result)) bool run_ledger_unchanged(const run_ledger_book *book, const run_ledger_row *row);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_follower(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t run_ledger_pressed_after(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_continued_by(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_published_after(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_publishing_after(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) const run_ledger_row *run_ledger_working_after(const run_ledger_book *book, uint64_t run_id);
__attribute__((warn_unused_result)) bool run_ledger_went_on_from(const run_ledger_book *book, const run_ledger_row *row, uint64_t run_id);
__attribute__((warn_unused_result)) bool run_ledger_may_publish(const run_ledger_book *book, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_goes_on(const run_ledger_book *book, const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_has_said(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_has_words(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_conflicts(const run_ledger_row *row);
__attribute__((warn_unused_result)) uint8_t run_ledger_claims(const run_ledger_row *row);
__attribute__((warn_unused_result)) uint8_t run_ledger_ending(const run_ledger_row *row);
__attribute__((warn_unused_result)) bool run_ledger_ran_out(const run_ledger_row *row);
__attribute__((warn_unused_result)) uint8_t run_ledger_unfinished(const run_ledger_row *row);
__attribute__((warn_unused_result)) uint32_t run_ledger_seconds(const run_ledger_row *row, int64_t now_us);

#endif
