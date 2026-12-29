#ifndef SYSTEMS_FACTORY_CREW_TALK_WAITS_WAITS_H
#define SYSTEMS_FACTORY_CREW_TALK_WAITS_WAITS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/waitrule/waitrule.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/talk/catalog/crew_talk_catalog.h"

enum {
    WAITS_RUNS = 64,
    WAITS_PER_RUN = 4,
    WAITS_DONE_PER_RUN = 16,
    WAITS_HAPPENED = 64,
    WAITS_RESUMES = 64,
    WAITS_REFUSED = 64,
    WAITS_EMIT_MOST = 64,
    WAITS_BOOK_BYTES = 47656
};

enum { WAITS_STATE_EMPTY = 0, WAITS_STATE_OPEN = 1, WAITS_STATE_RESTING = 2 };

typedef struct waits_slot {
    uint64_t key;
    uint64_t about;
    uint64_t asked_seq;
    int64_t asked_us;
    int64_t started_us;
    int64_t until_us;
    uint32_t warm_s;
    uint32_t context_tokens;
    uint32_t stills;
    uint8_t what;
    uint8_t state;
    uint8_t has_time;
    uint8_t reserved;
} waits_slot;

typedef struct waits_done {
    uint64_t key;
    uint8_t used;
    uint8_t reserved[7];
} waits_done;

typedef struct waits_streak {
    uint64_t about;
    int64_t started_us;
    uint32_t stills;
    uint8_t what;
    uint8_t used;
    uint8_t reserved[2];
} waits_streak;

typedef struct waits_run {
    uint64_t run;
    uint64_t seen;
    int64_t last_us;
    uint32_t done_next;
    uint32_t streak_next;
    waits_slot slots[WAITS_PER_RUN];
    waits_done done[WAITS_DONE_PER_RUN];
    waits_streak streaks[WAITS_PER_RUN];
} waits_run;

typedef struct waits_happened {
    uint64_t seq;
    uint64_t about;
    uint64_t from_run;
    uint64_t target_run;
    int64_t time_us;
    uint8_t what;
    uint8_t is_given;
    uint8_t reserved[6];
} waits_happened;

typedef struct waits_resume {
    uint64_t run;
    uint64_t result;
    uint64_t about;
    int64_t time_us;
    uint8_t what;
    uint8_t reserved[7];
} waits_resume;

typedef struct waits_refusal {
    uint64_t run;
    uint64_t key;
} waits_refusal;

typedef struct waits_book {
    waits_run runs[WAITS_RUNS];
    waits_happened happened[WAITS_HAPPENED];
    waits_resume resumes[WAITS_RESUMES];
    waits_refusal refused[WAITS_REFUSED];
    uint64_t starts;
    uint32_t happened_next;
    uint32_t resume_head;
    uint32_t resume_count;
    uint32_t dropped_runs;
    uint32_t dropped_waits;
    uint32_t dropped_resumes;
    uint32_t repeated_keys;
    uint32_t wake_s;
} waits_book;

typedef struct waits_state {
    waits_book book;
} waits_state;

_Static_assert(sizeof(waits_slot) == 64, "a wait slot is 64 bytes");
_Static_assert(sizeof(waits_done) == 16, "a done key is 16 bytes");
_Static_assert(sizeof(waits_streak) == 24, "a streak is 24 bytes");
_Static_assert(sizeof(waits_run) == 640, "a run is 640 bytes");
_Static_assert(sizeof(waits_happened) == 48, "a happened event is 48 bytes");
_Static_assert(sizeof(waits_resume) == 40, "a resume is 40 bytes");
_Static_assert(sizeof(waits_refusal) == 16, "a refusal is 16 bytes");
_Static_assert(WAITS_HAPPENED == 64, "one bit of seen for each recent event");
_Static_assert(sizeof(waits_book) == WAITS_BOOK_BYTES, "the book is 47,656 bytes");

extern const ev_module waits_module;
extern const clockwake_probe waits_clock_probe;

__attribute__((warn_unused_result)) const waits_run *waits_find_run(const waits_book *book, uint64_t run);
__attribute__((warn_unused_result)) const waits_slot *waits_find_slot(const waits_book *book, uint64_t run, uint64_t key);
__attribute__((warn_unused_result)) bool waits_key_done(const waits_run *entry, uint64_t key);
__attribute__((warn_unused_result)) uint32_t waits_active_count(const waits_run *entry);
__attribute__((warn_unused_result)) uint32_t waits_resume_count(const waits_book *book);
__attribute__((warn_unused_result)) const waits_resume *waits_resume_at(const waits_book *book, uint32_t index);
__attribute__((warn_unused_result)) clockwake_need waits_need(const waits_book *book, int64_t now_us);

#endif
