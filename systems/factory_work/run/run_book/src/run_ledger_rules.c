#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/factory_work/run/listing/listing.h"
#include "systems/factory_work/run/run_book/run_book.h"

static const uint64_t RUN_LEDGER_MIX = 1099511628211u;

enum { RUN_LEDGER_SIGNAL_EXIT = 128, RUN_LEDGER_SIGNALS = 64 };

enum { RUN_LEDGER_EXIT_NO_WAY = 69, RUN_LEDGER_EXIT_HOUR_FULL = 75, RUN_LEDGER_EXIT_WENT_SILENT = 77, RUN_LEDGER_EXIT_NO_CONTAINER = 125 };

uint32_t run_ledger_index(const run_ledger_book *book, uint64_t run_id) {
    uint32_t used;
    if (book == NULL) return RUN_LEDGER_ROWS;
    used = book->used < RUN_LEDGER_ROWS ? book->used : RUN_LEDGER_ROWS;
    for (uint32_t index = 0; index < used; index++) {
        if (book->rows[index].run_id == run_id) return index;
    }
    return RUN_LEDGER_ROWS;
}

const run_ledger_row *run_ledger_find(const run_ledger_book *book, uint64_t run_id) {
    uint32_t index = run_ledger_index(book, run_id);
    if (index >= RUN_LEDGER_ROWS) return NULL;
    return &book->rows[index];
}

const run_ledger_row *run_ledger_newest(const run_ledger_book *book) {
    if (book == NULL || book->used == 0u || book->used > RUN_LEDGER_ROWS) return NULL;
    return &book->rows[book->used - 1u];
}

bool run_ledger_works(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_PREPARING || row->phase == RUN_PHASE_RUNNING || row->phase == RUN_PHASE_HARVESTING;
}

static uint32_t rows_used(const run_ledger_book *book) {
    if (book == NULL) return 0;
    return book->used < RUN_LEDGER_ROWS ? book->used : RUN_LEDGER_ROWS;
}

bool run_ledger_holds_place(const run_ledger_book *book, uint8_t place) {
    for (uint32_t index = 0; index < rows_used(book); index++) {
        const run_ledger_row *row = &book->rows[index];
        uint8_t held = row->place > RUN_PLACE_FIRST && row->place <= RUN_PLACE_LAST ? row->place : RUN_PLACE_FIRST;
        if (run_ledger_works(row) && held == place) return true;
    }
    return false;
}

const run_ledger_row *run_ledger_live(const run_ledger_book *book) {
    for (uint32_t index = 0; index < rows_used(book); index++) {
        if (run_ledger_works(&book->rows[index])) return &book->rows[index];
    }
    return NULL;
}

uint32_t run_ledger_working(const run_ledger_book *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < rows_used(book); index++) {
        if (run_ledger_works(&book->rows[index])) count++;
    }
    return count;
}

const run_ledger_row *run_ledger_working_newest(const run_ledger_book *book) {
    for (uint32_t index = rows_used(book); index > 0u; index--) {
        if (run_ledger_works(&book->rows[index - 1u])) return &book->rows[index - 1u];
    }
    return NULL;
}

uint32_t run_ledger_project(const run_ledger_row *row) {
    return row == NULL || row->project == 0u ? RUN_PROJECT_FIRST : row->project;
}

const run_ledger_row *run_ledger_working_on(const run_ledger_book *book, uint32_t project, uint32_t issue) {
    for (uint32_t index = 0; index < rows_used(book); index++) {
        const run_ledger_row *row = &book->rows[index];
        if (run_ledger_works(row) && row->issue == issue && run_ledger_project(row) == project) return row;
    }
    return NULL;
}

static uint32_t older_rows(const run_ledger_book *book) {
    const uint32_t used = rows_used(book);
    return used > 0u ? used - 1u : 0u;
}

const run_ledger_row *run_ledger_second(const run_ledger_book *book) {
    for (uint32_t place = older_rows(book); place > 0u; place--) {
        if (run_ledger_works(&book->rows[place - 1u])) return &book->rows[place - 1u];
    }
    return NULL;
}

const run_ledger_row *run_ledger_beside(const run_ledger_book *book) {
    const run_ledger_row *second = run_ledger_second(book);
    if (second != NULL) return second;
    for (uint32_t place = older_rows(book); place > 0u; place--) {
        if (book->rows[place - 1u].beside != 0u) return &book->rows[place - 1u];
    }
    return NULL;
}

bool run_ledger_is_beside(const run_ledger_book *book, const run_ledger_row *row) {
    return row != run_ledger_newest(book) && (row->beside != 0u || run_ledger_works(row));
}

uint32_t run_ledger_others_at_work(const run_ledger_book *book) {
    const run_ledger_row *newest = run_ledger_newest(book);
    uint32_t working = run_ledger_working(book);
    return newest != NULL && run_ledger_works(newest) ? working - 1u : working;
}

void run_ledger_set_beside(run_ledger_book *book) {
    for (uint32_t index = 0; index < rows_used(book); index++) {
        book->rows[index].beside = run_ledger_works(&book->rows[index]) ? 1u : 0u;
    }
}

bool run_ledger_held(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_HARVESTING && row->stage == RUN_STAGE_HARVEST;
}

bool run_ledger_in_flight(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_PUBLISHING || row->phase == RUN_PHASE_DISCARDING;
}

uint32_t run_ledger_earlier_in_flight(const run_ledger_book *book) {
    uint32_t count = 0;
    for (uint32_t index = 0; index + 1u < rows_used(book); index++) count += run_ledger_in_flight(&book->rows[index]) ? 1u : 0u;
    return count;
}

uint32_t run_ledger_limit(const run_ledger_book *book) {
    if (book == NULL || book->limit < RUN_RUNS_DEFAULT || book->limit > RUN_RUNS_MAX) return RUN_RUNS_DEFAULT;
    return book->limit;
}

static bool stoppable(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_RUNNING || row->phase == RUN_PHASE_PREPARING;
}

static bool discardable(uint8_t phase) {
    if (phase == RUN_PHASE_READY || phase == RUN_PHASE_PUBLISHED || phase == RUN_PHASE_FAILED) return true;
    return false;
}

static bool retryable(uint8_t phase) {
    if (phase == RUN_PHASE_READY || phase == RUN_PHASE_PUBLISHED || phase == RUN_PHASE_FAILED) return true;
    return phase == RUN_PHASE_DISCARDED;
}

static bool patch_ready(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_READY && row->verdict == RUN_PATCH_GOOD && row->refused == 0u;
}

static bool exit_of_signal(const run_ledger_row *row) {
    if (row->cause != RUN_AGENT_CAUSE_EXIT) return false;
    return row->exit_code > RUN_LEDGER_SIGNAL_EXIT && row->exit_code <= RUN_LEDGER_SIGNAL_EXIT + RUN_LEDGER_SIGNALS;
}

static bool no_container(const run_ledger_row *row) {
    return row->cause == RUN_AGENT_CAUSE_EXIT && row->exit_code == RUN_LEDGER_EXIT_NO_CONTAINER;
}

bool run_ledger_went_silent(const run_ledger_row *row) {
    return row != NULL && row->cause == RUN_AGENT_CAUSE_EXIT && row->exit_code == RUN_LEDGER_EXIT_WENT_SILENT;
}

static bool did_nothing(const run_ledger_row *row) {
    return run_ledger_has_said(row) && row->said.commands == 0u && row->said.message == 0u;
}

bool run_ledger_never_started(const run_ledger_row *row) {
    if (row == NULL) return false;
    if (row->cause == RUN_AGENT_CAUSE_REFUSED) return true;
    if (row->cause != RUN_AGENT_CAUSE_EXIT) return false;
    if (no_container(row)) return did_nothing(row);
    return row->exit_code == RUN_LEDGER_EXIT_NO_WAY || row->exit_code == RUN_LEDGER_EXIT_HOUR_FULL;
}

bool run_ledger_cut_off(const run_ledger_row *row) {
    if (row == NULL) return false;
    if (run_ledger_never_started(row) || no_container(row)) return true;
    if (row->cause == RUN_AGENT_CAUSE_LOST || row->cause == RUN_AGENT_CAUSE_KILLED) return true;
    return row->cause == RUN_AGENT_CAUSE_SIGNAL || exit_of_signal(row);
}

bool run_ledger_worth_a_look(const run_ledger_row *row) {
    return row != NULL && patch_ready(row);
}

bool run_ledger_half_done(const run_ledger_row *row) {
    return run_ledger_worth_a_look(row) && run_ledger_cut_off(row);
}

static bool publishable(const run_ledger_row *row) {
    return patch_ready(row) && !run_ledger_cut_off(row);
}

bool run_ledger_can(const run_ledger_row *row, uint8_t verb) {
    if (row == NULL) return false;
    if (verb == RUN_VERB_STOP) return stoppable(row);
    if (verb == RUN_VERB_PUBLISH) return publishable(row);
    if (verb == RUN_VERB_DISCARD) return discardable(row->phase);
    if (verb == RUN_VERB_RETRY) return retryable(row->phase);
    return false;
}

bool run_ledger_freed(const run_ledger_row *row) {
    if (row == NULL || row->by_hand != 0u || row->pull_state != RUN_PULL_MERGED) return false;
    return row->phase == RUN_PHASE_DISCARDING || row->phase == RUN_PHASE_DISCARDED;
}

core_str_t run_ledger_title(const run_ledger_row *row, core_str_t list_text) {
    if (row->title_bytes > 0u && row->title_bytes <= sizeof row->title) {
        return (core_str_t){.ptr = row->title, .len = row->title_bytes};
    }
    if (run_ledger_project(row) != RUN_PROJECT_FIRST) return (core_str_t){.ptr = "", .len = 0};
    return listing_title(list_text, row->issue);
}

bool run_ledger_has_said(const run_ledger_row *row) {
    return row != NULL && row->said.bytes > 0u && row->said.status >= RUN_SAID_PART;
}

bool run_ledger_has_words(const run_ledger_row *row) {
    return run_ledger_has_said(row) || (row != NULL && row->has_report != 0u && row->said.status != 0u);
}

bool run_ledger_conflicts(const run_ledger_row *row) {
    return row != NULL && row->pull_state == RUN_PULL_OPEN && row->merge == RUN_MERGE_CONFLICT;
}

uint8_t run_ledger_claims(const run_ledger_row *row) {
    if (row == NULL) return RUN_SAID_CLAIMS_ALONE;
    if (row->pull != 0u || row->phase == RUN_PHASE_PUBLISHED) return RUN_SAID_CLAIMS_PULL;
    return run_ledger_can(row, RUN_VERB_PUBLISH) || row->phase == RUN_PHASE_PUBLISHING ? RUN_SAID_CLAIMS_NEXT : RUN_SAID_CLAIMS_ALONE;
}

bool run_ledger_has_patch(const run_ledger_row *row) {
    uint32_t bits = 0;
    if (row == NULL || row->patch_bytes == 0u) return false;
    for (size_t index = 0; index < sizeof row->patch; index++) bits |= row->patch[index];
    return bits != 0u;
}

static bool pull_open(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_PUBLISHED && row->pull_state == RUN_PULL_OPEN && row->verdict == RUN_PATCH_GOOD && row->refused == 0u;
}

bool run_ledger_may_follow(const run_ledger_row *row) {
    return run_ledger_has_patch(row) && (patch_ready(row) || pull_open(row));
}

bool run_ledger_unchanged(const run_ledger_book *book, const run_ledger_row *row) {
    const run_ledger_row *parent;
    if (book == NULL || row == NULL || row->phase != RUN_PHASE_READY || row->parent == 0u) return false;
    if (run_ledger_never_started(row) || !run_ledger_may_follow(row)) return false;
    parent = run_ledger_find(book, row->parent);
    return run_ledger_has_patch(parent) && memcmp(parent->patch, row->patch, sizeof row->patch) == 0;
}

const run_ledger_row *run_ledger_follower(const run_ledger_book *book, uint64_t run_id) {
    if (run_id == 0u) return NULL;
    for (uint32_t index = rows_used(book); index > 0u; index--) {
        if (book->rows[index - 1u].parent == run_id) return &book->rows[index - 1u];
    }
    return NULL;
}

uint64_t run_ledger_pressed_after(const run_ledger_book *book, uint64_t run_id) {
    if (run_id == 0u) return 0;
    for (uint32_t index = rows_used(book); index > 0u; index--) {
        const run_ledger_row *row = &book->rows[index - 1u];
        if (row->parent == run_id && row->source == RUN_SOURCE_SCREEN) return row->run_id;
    }
    return 0;
}

const run_ledger_row *run_ledger_continued_by(const run_ledger_book *book, uint64_t run_id) {
    if (run_id == 0u) return NULL;
    for (uint32_t index = rows_used(book); index > 0u; index--) {
        const run_ledger_row *row = &book->rows[index - 1u];
        if (row->parent == run_id && run_ledger_works(row)) return row;
    }
    return NULL;
}

static bool is_published(const run_ledger_row *row) {
    return row->pull != 0u || row->phase == RUN_PHASE_PUBLISHED;
}

bool run_ledger_went_on_from(const run_ledger_book *book, const run_ledger_row *row, uint64_t run_id) {
    for (uint32_t step = 0; row != NULL && step < RUN_LEDGER_ROWS; step++) {
        if (row->parent == run_id) return true;
        row = row->parent == 0u ? NULL : run_ledger_find(book, row->parent);
    }
    return false;
}

static bool is_publishing(const run_ledger_row *row) {
    return row->phase == RUN_PHASE_PUBLISHING;
}

static const run_ledger_row *later_one(const run_ledger_book *book, uint64_t run_id, bool (*is_wanted)(const run_ledger_row *)) {
    if (run_id == 0u) return NULL;
    for (uint32_t index = rows_used(book); index > 0u; index--) {
        const run_ledger_row *row = &book->rows[index - 1u];
        if (is_wanted(row) && run_ledger_went_on_from(book, row, run_id)) return row;
    }
    return NULL;
}

const run_ledger_row *run_ledger_published_after(const run_ledger_book *book, uint64_t run_id) {
    return later_one(book, run_id, is_published);
}

const run_ledger_row *run_ledger_publishing_after(const run_ledger_book *book, uint64_t run_id) {
    return later_one(book, run_id, is_publishing);
}

const run_ledger_row *run_ledger_working_after(const run_ledger_book *book, uint64_t run_id) {
    return later_one(book, run_id, run_ledger_works);
}

bool run_ledger_may_publish(const run_ledger_book *book, const run_ledger_row *row) {
    if (!run_ledger_can(row, RUN_VERB_PUBLISH) || run_ledger_published_after(book, row->run_id) != NULL) return false;
    return run_ledger_publishing_after(book, row->run_id) == NULL && run_ledger_working_after(book, row->run_id) == NULL;
}

bool run_ledger_goes_on(const run_ledger_book *book, const run_ledger_row *row) {
    if (!run_ledger_may_follow(row) || row->tries >= RUN_TRIES_MAX) return false;
    return run_ledger_continued_by(book, row->run_id) == NULL;
}

static uint8_t ending_of_success(uint8_t verdict) {
    return verdict == RUN_PATCH_EMPTY ? RUN_ENDING_EMPTY : RUN_ENDING_REFUSED;
}

bool run_ledger_ran_out(const run_ledger_row *row) {
    return row != NULL && row->halt == RUN_HALT_STEPS && row->cause == RUN_AGENT_CAUSE_STOPPED;
}

static uint8_t ending_of_agent(const run_ledger_row *row) {
    if (row->cause == RUN_AGENT_CAUSE_LOST) return RUN_ENDING_LOST;
    if (row->cause == RUN_AGENT_CAUSE_STOPPED) return RUN_ENDING_STOPPED;
    if (run_ledger_never_started(row)) return RUN_ENDING_NOT_STARTED;
    if (row->outcome == RUN_AGENT_CRASHED) return RUN_ENDING_CRASHED;
    if (row->outcome == RUN_AGENT_TIMEOUT) return RUN_ENDING_TIMEOUT;
    if (row->outcome == RUN_AGENT_QUOTA) return RUN_ENDING_QUOTA;
    if (row->outcome == RUN_AGENT_FAILED) return RUN_ENDING_FAILED;
    return RUN_ENDING_NONE;
}

uint8_t run_ledger_ending(const run_ledger_row *row) {
    uint8_t kind;
    if (row == NULL || row->phase != RUN_PHASE_READY || row->verdict == RUN_PATCH_GOOD) return RUN_ENDING_NONE;
    kind = ending_of_agent(row);
    return kind != RUN_ENDING_NONE ? kind : ending_of_success(row->verdict);
}

uint8_t run_ledger_unfinished(const run_ledger_row *row) {
    if (row == NULL || row->phase != RUN_PHASE_READY || row->verdict != RUN_PATCH_GOOD) return RUN_ENDING_NONE;
    return ending_of_agent(row);
}

uint32_t run_ledger_seconds(const run_ledger_row *row, int64_t now_us) {
    int64_t end_us;
    uint64_t span;
    if (row == NULL || row->asked_us == 0) return 0;
    end_us = row->ended_us != 0 ? row->ended_us : now_us;
    if (end_us == 0 || end_us < row->asked_us) return 0;
    span = (uint64_t)end_us - (uint64_t)row->asked_us;
    span /= CORE_MICROS_PER_SECOND;
    if (span > UINT32_MAX) return UINT32_MAX;
    return span & UINT32_MAX;
}

static uint64_t mixed(uint64_t sum, uint64_t value) {
    return (sum ^ value) * RUN_LEDGER_MIX;
}

static uint64_t places_of(const run_ledger_row *row) {
    const bool marks[] = {run_ledger_can(row, RUN_VERB_STOP), run_ledger_can(row, RUN_VERB_PUBLISH),
                          run_ledger_can(row, RUN_VERB_DISCARD), run_ledger_can(row, RUN_VERB_RETRY),
                          run_ledger_has_patch(row), run_ledger_has_words(row)};
    uint64_t sum = 0;
    for (size_t index = 0; index < sizeof marks / sizeof marks[0]; index++) sum = (sum << 1u) | (marks[index] ? 1u : 0u);
    return sum;
}

uint64_t run_ledger_places(const run_ledger_book *book) {
    uint64_t sum = book->limit;
    for (uint32_t index = 0; index < book->used && index < RUN_LEDGER_ROWS; index++) {
        sum = mixed(mixed(sum, book->rows[index].run_id), places_of(&book->rows[index]));
    }
    return sum;
}
