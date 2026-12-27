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
    EVREHEARSE_NO_INPUT
} evrehearse_why;

typedef struct evrehearse_place {
    uint64_t seq;
    uint64_t offset;
    uint32_t record;
    uint32_t byte;
    evrehearse_why why;
    uint16_t system;
    uint16_t kind;
    uint16_t version;
    uint8_t reserved[6];
} evrehearse_place;

typedef struct evrehearse_step {
    evrehearse_place place;
    const unsigned char *stored;
    const unsigned char *made;
    uint32_t stored_bytes;
    uint32_t made_bytes;
} evrehearse_step;

typedef bool (*evrehearse_judge_fn)(void *context, const evrehearse_step *step);
typedef uint64_t (*evrehearse_clock_fn)(void *context);

typedef struct evrehearse_counts {
    uint64_t steps;
    uint64_t same;
    uint64_t wanted;
    uint64_t wrong;
    uint64_t refused;
    uint64_t other_version;
    uint64_t unrouted;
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
    evrehearse_judge_fn judge;
    void *judge_context;
    evrehearse_clock_fn now_ns;
    void *clock_context;
    uint32_t row_cap;
    uint32_t group_bytes;
    uint16_t old_version;
    uint8_t reserved[6];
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
    evrehearse_rc result;
    evdry_rc dry;
} evrehearse_report;

typedef struct evrehearse_silent {
    const char *kind;
    const char *module;
    uint16_t system;
    uint8_t reserved[6];
} evrehearse_silent;

typedef struct evrehearse {
    evrehearse_config config;
    rawfile file;
    evrehearse_report report;
    evrehearse_step step;
    uint64_t group;
    uint64_t took_ns;
    uint32_t first_row[EV_MAX_SYSTEMS];
    uint32_t slot_bytes;
    uint32_t tried_bytes;
    bool in_step;
    bool judged;
    bool made_refused;
    bool stored_refused;
    bool importing;
    uint8_t reserved[3];
} evrehearse;

size_t evrehearse_memory_bytes(uint32_t group_bytes);
uint32_t evrehearse_row_count(evdry *const *systems, uint16_t system_count);
evrehearse_rc evrehearse_run(evrehearse *run, const evrehearse_config *config, evrehearse_report *report);
const evrehearse_row *evrehearse_row_of(const evrehearse *run, uint16_t system, uint16_t kind);
bool evrehearse_never(const evrehearse *run, uint32_t index, evrehearse_silent *silent);
uint64_t evrehearse_time_ns(const evrehearse_row *row, uint32_t per_mille);

#endif
