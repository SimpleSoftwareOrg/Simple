#ifndef LIB_RT_EVREHEARSE_EVREHEARSE_H
#define LIB_RT_EVREHEARSE_EVREHEARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evdry/evdry.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVREHEARSE_TIME_SLOTS = 40 };

typedef enum {
    EVREHEARSE_DONE = 0,
    EVREHEARSE_ARG,
    EVREHEARSE_MEMORY,
    EVREHEARSE_MISSING,
    EVREHEARSE_POISONED,
    EVREHEARSE_IO,
    EVREHEARSE_CORRUPT,
    EVREHEARSE_SYSTEMS,
    EVREHEARSE_KIND,
    EVREHEARSE_ORPHAN,
    EVREHEARSE_IMPORT,
    EVREHEARSE_TAKE,
    EVREHEARSE_TRY
} evrehearse_rc;

typedef enum {
    EVREHEARSE_SAME = 0,
    EVREHEARSE_BYTES,
    EVREHEARSE_FEWER,
    EVREHEARSE_MORE,
    EVREHEARSE_REFUSES,
    EVREHEARSE_TAKES,
    EVREHEARSE_NO_INPUT,
    EVREHEARSE_ONLY_FRESH,
    EVREHEARSE_ONLY_BESIDE,
    EVREHEARSE_NO_ANSWER
} evrehearse_why;

typedef enum { EVREHEARSE_NO_USE = 0, EVREHEARSE_FRESH, EVREHEARSE_ASKS, EVREHEARSE_BESIDE } evrehearse_use;

typedef struct evrehearse_kind {
    uint16_t system;
    uint16_t kind;
    evrehearse_use use;
} evrehearse_kind;

typedef struct evrehearse_place {
    uint64_t seq;
    uint64_t offset;
    uint32_t record;
    uint32_t byte;
    evrehearse_why why;
    uint16_t system;
    uint16_t kind;
    uint16_t version;
    uint16_t beside;
    uint32_t made_record;
} evrehearse_place;

typedef struct evrehearse_step {
    evrehearse_place place;
    const unsigned char *stored;
    const unsigned char *made;
    const unsigned char *talk;
    uint32_t stored_bytes;
    uint32_t made_bytes;
    uint32_t talk_bytes;
    uint32_t reserved;
} evrehearse_step;

typedef bool (*evrehearse_judge_fn)(void *context, const evrehearse_step *step);
typedef uint64_t (*evrehearse_clock_fn)(void *context);

typedef struct evrehearse_judge_ops {
    evrehearse_judge_fn judge;
} evrehearse_judge_ops;

typedef struct evrehearse_counts {
    uint64_t steps;
    uint64_t same;
    uint64_t wanted;
    uint64_t wrong;
    uint64_t refused;
    uint64_t other_version;
    uint64_t unrouted;
    uint64_t fresh;
} evrehearse_counts;

typedef struct evrehearse_row {
    evrehearse_counts counts;
    uint64_t stored;
    uint64_t made;
    uint32_t times[EVREHEARSE_TIME_SLOTS];
} evrehearse_row;

typedef struct evrehearse_config {
    const ev_application *application;
    evdry *const *systems;
    ports_kfs_t files;
    core_str_t file_name;
    rawfile_guard *guard;
    unsigned char *memory;
    size_t memory_bytes;
    evrehearse_row *rows;
    const evrehearse_judge_ops *judge;
    void *judge_context;
    evrehearse_clock_fn now_ns;
    void *clock_context;
    const evrehearse_kind *kinds;
    uint32_t kind_count;
    uint32_t row_cap;
    uint32_t group_bytes;
    uint16_t old_version;
    uint8_t reserved[2];
} evrehearse_config;

typedef struct evrehearse_report {
    evrehearse_counts counts;
    evrehearse_place first_wrong;
    evrehearse_place last_wrong;
    evrehearse_place stopped_at;
    uint64_t after_wrong;
    uint64_t records;
    uint64_t imported;
    uint64_t torn_bytes;
    uint64_t unanswered;
    uint64_t dropped;
    uint64_t unjudged;
    evrehearse_rc result;
    evdry_rc dry;
} evrehearse_report;

typedef struct evrehearse_silent {
    const char *kind;
    const char *module;
    uint16_t system;
    uint8_t reserved[6];
} evrehearse_silent;

typedef struct evrehearse_waiting {
    uint64_t asked;
    uint64_t answer;
    uint16_t answers_from;
    bool open;
    bool due;
    uint8_t reserved[4];
} evrehearse_waiting;

typedef struct evrehearse {
    evrehearse_config config;
    rawfile file;
    evrehearse_report report;
    evrehearse_step step;
    rawfile_record compared[3];
    uint64_t group;
    uint64_t took_ns;
    uint32_t first_row[EV_MAX_SYSTEMS];
    evrehearse_waiting waiting[EV_MAX_SYSTEMS];
    uint32_t slot_bytes;
    uint32_t tried_bytes;
    uint16_t asker;
    bool in_step;
    bool judged;
    bool made_refused;
    bool stored_refused;
    bool importing;
    bool waits;
} evrehearse;

__attribute__((warn_unused_result)) size_t evrehearse_memory_bytes(uint32_t group_bytes);
__attribute__((warn_unused_result)) uint32_t evrehearse_row_count(evdry *const *systems, uint16_t system_count);
__attribute__((warn_unused_result)) evrehearse_rc evrehearse_run(evrehearse *run, const evrehearse_config *config, evrehearse_report *report);
__attribute__((warn_unused_result)) const evrehearse_row *evrehearse_row_of(const evrehearse *run, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool evrehearse_never(const evrehearse *run, uint32_t index, evrehearse_silent *silent);
__attribute__((warn_unused_result)) uint64_t evrehearse_time_ns(const evrehearse_row *row, uint32_t per_mille);

#endif
