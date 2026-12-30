#ifndef LIB_MOD_RELBOOK_CATALOG_RELBOOK_BOOK_H
#define LIB_MOD_RELBOOK_CATALOG_RELBOOK_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/relroute/relroute.h"
#include "lib/fmt/reldecl/reldecl.h"
#include "lib/fmt/relplan/relplan.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/relbook/catalog/relbook_catalog.h"
#include "lib/rt/evcontract/evcontract.h"

enum {
    RELBOOK_PROJECTS = 32,
    RELBOOK_SYSTEMS = 64,
    RELBOOK_WAITING = 8,
    RELBOOK_OPEN = 24,
    RELBOOK_ENDED = 32,
    RELBOOK_BARRED = 64,
    RELBOOK_KINDS = RELEASE_PRESS,
    RELBOOK_NAME = 48
};

enum { RELBOOK_GOOD = 1, RELBOOK_YES = 2, RELBOOK_NAMED = 4 };

enum { RELBOOK_NOT_ASKED = 0, RELBOOK_ASKED_READY = 1, RELBOOK_ASKED_WORDS = 2 };

typedef struct relbook_step {
    uint32_t value;
    uint32_t parts;
    uint32_t wait_s;
    uint32_t answers;
    uint16_t property_at;
    uint16_t property_bytes;
    uint8_t kind;
    uint8_t waits;
    uint8_t words;
    uint8_t reserved;
} relbook_step;

typedef struct relbook_row {
    release_figures judged;
    release_stopped stopped;
    release_stop_asked stop;
    uint64_t release;
    uint64_t approval;
    uint64_t customer;
    int64_t copy_until_us;
    int64_t begun_us;
    uint64_t compared;
    uint64_t wanted;
    uint64_t wrong;
    uint64_t due;
    uint64_t shown;
    uint64_t step_compared;
    uint64_t agreed_numbers[RELEASE_STEPS_MOST];
    uint8_t agreed_what[RELEASE_STEPS_MOST];
    uint8_t piece[RELEASE_PIECE_BYTES];
    uint8_t old_digest[RELEASE_DIGEST_BYTES];
    uint8_t new_digest[RELEASE_DIGEST_BYTES];
    uint8_t mark[RELEASE_MARK_BYTES];
    uint8_t commit[RELEASE_COMMIT_BYTES];
    uint32_t project;
    uint32_t person;
    uint32_t approved_by;
    uint32_t agreed_by;
    uint32_t value;
    uint32_t parts;
    uint32_t differed;
    uint32_t system;
    uint32_t round;
    uint16_t name_bytes;
    uint16_t plan_bytes;
    uint16_t declaration_bytes;
    uint16_t step;
    uint16_t step_count;
    uint16_t agreed_step;
    uint16_t told_step;
    uint8_t told_why;
    uint8_t stage;
    uint8_t property;
    uint8_t replay;
    uint8_t way;
    uint8_t asked;
    uint8_t held;
    uint8_t approval_what;
    uint8_t rebased;
    uint8_t reserved[5];
    relbook_step steps[RELEASE_STEPS_MOST];
    char text[RELEASE_TEXT_MOST];
} relbook_row;

typedef struct relbook_ended {
    release_stopped stopped;
    release_stop_asked stop;
    release_ended end;
    int64_t time_us;
    uint64_t due;
    uint64_t shown;
    uint8_t piece[RELEASE_PIECE_BYTES];
    uint8_t old_digest[RELEASE_DIGEST_BYTES];
    uint8_t new_digest[RELEASE_DIGEST_BYTES];
    uint8_t commit[RELEASE_COMMIT_BYTES];
    char name[RELBOOK_NAME];
    uint16_t name_bytes;
    uint16_t step;
    uint8_t stage;
    uint8_t reserved[3];
} relbook_ended;

typedef struct relbook_pair {
    uint64_t release;
    uint8_t old_digest[RELEASE_DIGEST_BYTES];
    uint8_t new_digest[RELEASE_DIGEST_BYTES];
    uint8_t live;
    uint8_t result;
    uint8_t reason;
    uint8_t reserved[5];
} relbook_pair;

typedef struct relbook_system {
    relbook_pair now;
    relbook_pair before;
    char name[RELBOOK_NAME];
    uint32_t name_bytes;
    uint32_t project;
} relbook_system;

typedef struct relbook_bar {
    uint8_t digest[RELEASE_DIGEST_BYTES];
    uint64_t numbers[RELBOOK_KINDS];
} relbook_bar;

typedef struct relbook_project {
    uint64_t last;
    uint32_t project;
    uint8_t reasons;
    uint8_t reserved[3];
} relbook_project;

typedef struct relbook_book {
    uint64_t newest[RELBOOK_KINDS];
    uint64_t forgotten_numbers[RELBOOK_KINDS];
    uint32_t count;
    uint32_t ended_count;
    uint32_t bar_count;
    uint8_t forgotten;
    uint8_t frozen;
    uint8_t reserved[2];
    relbook_project projects[RELBOOK_PROJECTS];
    relbook_system systems[RELBOOK_SYSTEMS];
    relbook_bar bars[RELBOOK_BARRED];
    relbook_ended ended[RELBOOK_ENDED];
    relbook_row rows[RELBOOK_OPEN];
    relplan reading;
} relbook_book;

typedef enum relbook_what {
    RELBOOK_REST = 0,
    RELBOOK_WAIT,
    RELBOOK_ASK_READY,
    RELBOOK_ASK_WORDS,
    RELBOOK_TELL,
    RELBOOK_MOVE,
    RELBOOK_END
} relbook_what;

typedef struct relbook_next {
    relbook_what what;
    uint32_t left_s;
    uint8_t why;
    uint8_t result;
    uint8_t reason;
} relbook_next;

typedef enum relbook_answer {
    RELBOOK_COUNTS = 0,
    RELBOOK_NO_SUCH_RELEASE,
    RELBOOK_NOT_THIS_STEP,
    RELBOOK_WITHOUT_NUMBER,
    RELBOOK_WITHOUT_PERSON,
    RELBOOK_AGREED_ALREADY,
    RELBOOK_NUMBER_WAS_USED,
    RELBOOK_NEEDS_AN_ACT,
    RELBOOK_ASKS_NO_YES,
    RELBOOK_ANOTHER_ROUND
} relbook_answer;

typedef struct relbook_service {
    relroute_share share;
    const uint8_t *old_digest;
    const uint8_t *new_digest;
} relbook_service;

typedef struct relbook_asker {
    uint64_t customer;
    reldecl *paper;
} relbook_asker;

typedef struct relbook_new {
    uint64_t release;
    const uint8_t *digest;
    const uint8_t *mark;
    const uint8_t *commit;
    core_str_t system;
    core_str_t says;
    core_str_t places[RELDECL_PLACES];
    uint64_t not_seen;
    uint32_t project;
    uint32_t round;
    uint32_t place_count;
    uint8_t reach;
    uint8_t stage;
} relbook_new;

_Static_assert(sizeof(relbook_step) == 24, "a step has no hidden bytes");
_Static_assert(sizeof(relbook_row) == 13328, "a row has no hidden bytes");
_Static_assert(sizeof(relbook_ended) == 328, "an ended release has no hidden bytes");
_Static_assert(sizeof(relbook_system) == 216, "a system has no hidden bytes");
_Static_assert(sizeof(relbook_project) == 16, "a project has no hidden bytes");
_Static_assert(sizeof(relbook_pair) == 80, "a pair has no hidden bytes");
_Static_assert(offsetof(relbook_book, reading) == 348352, "the book has no hidden bytes before its plan");

void relbook_book_on_ordered(relbook_book *book, const ev_head *head, const release_ordered *event, ev_bytes tail);
void relbook_book_on_person_found(relbook_book *book, const ev_head *head, const release_person_found *event);
void relbook_book_on_copy_ready(relbook_book *book, const ev_head *head, const release_copy_ready *event);
void relbook_book_on_moved(relbook_book *book, const ev_head *head, const release_moved *event);
void relbook_book_on_yes_wanted(relbook_book *book, const ev_head *head, const release_yes_wanted *event);
void relbook_book_on_agreed(relbook_book *book, const ev_head *head, const release_agreed *event);
void relbook_book_on_stop_asked(relbook_book *book, const ev_head *head, const release_stop_asked *event);
void relbook_book_on_differed(relbook_book *book, const ev_head *head, const release_differed *event);
void relbook_book_on_stopped(relbook_book *book, const ev_head *head, const release_stopped *event);
void relbook_book_on_ended(relbook_book *book, const ev_head *head, const release_ended *event);
void relbook_book_on_frozen(relbook_book *book, const ev_head *head, const release_frozen *event);
void relbook_book_on_figures_wanted(relbook_book *book, const ev_head *head, const release_figures_wanted *event);
void relbook_book_on_figures(relbook_book *book, const ev_head *head, const release_figures *event);
void relbook_book_on_found_live(relbook_book *book, const ev_head *head, const release_found_live *event, ev_bytes tail);
void relbook_book_on_tick(relbook_book *book, const ev_head *head, const clock_tick *event);
void relbook_book_on_started(relbook_book *book, const ev_head *head, const ev_started *event);

__attribute__((warn_unused_result)) uint32_t relbook_place(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) const relbook_ended *relbook_end_of(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) const relbook_pair *relbook_live(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) uint32_t relbook_stopped_live(const relbook_book *book);
__attribute__((warn_unused_result)) uint64_t relbook_last(const relbook_book *book, uint32_t project);
__attribute__((warn_unused_result)) bool relbook_project_room(const relbook_book *book, uint32_t project);
__attribute__((warn_unused_result)) const uint8_t *relbook_version_of(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) bool relbook_was_stopped(const relbook_book *book, const uint8_t *digest);
__attribute__((warn_unused_result)) bool relbook_barred(const relbook_book *book, const uint8_t *digest, uint8_t what, uint64_t approval);
__attribute__((warn_unused_result)) bool relbook_from_served(const relbook_book *book, const relbook_row *row);
__attribute__((warn_unused_result)) bool relbook_room(const relbook_book *book, uint32_t project, core_str_t system);
__attribute__((warn_unused_result)) bool relbook_system_room(const relbook_book *book, uint32_t project, core_str_t system);
__attribute__((warn_unused_result)) bool relbook_held(const relbook_book *book, uint32_t project);
__attribute__((warn_unused_result)) bool relbook_may_freeze(const relbook_book *book, const release_frozen *event);
__attribute__((warn_unused_result)) relbook_next relbook_next_of(const relbook_book *book, uint32_t place, int64_t now_us, bool ready);
__attribute__((warn_unused_result)) relbook_answer relbook_may_agree(const relbook_book *book, const release_agreed *event);
__attribute__((warn_unused_result)) bool relbook_runs(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) bool relbook_may_stop(const relbook_book *book, const release_stop_asked *event);
__attribute__((warn_unused_result)) uint32_t relbook_differed_left(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) release_figures_wanted relbook_question(const relbook_row *row, bool words);
__attribute__((warn_unused_result)) uint8_t relbook_reach(const relbook_row *row);
__attribute__((warn_unused_result)) uint64_t relbook_not_seen(const relbook_row *row);
__attribute__((warn_unused_result)) core_str_t relbook_name(const relbook_row *row);
__attribute__((warn_unused_result)) core_str_t relbook_plan(const relbook_row *row);
__attribute__((warn_unused_result)) core_str_t relbook_declaration(const relbook_row *row);
__attribute__((warn_unused_result)) bool relbook_share(const relbook_book *book, uint32_t project, core_str_t system, relbook_service *service);
__attribute__((warn_unused_result)) uint32_t relbook_for(const relbook_book *book, const relbook_asker *asker, relbook_new *list, uint32_t room);

#endif
