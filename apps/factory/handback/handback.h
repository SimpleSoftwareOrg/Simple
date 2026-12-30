#ifndef APPS_FACTORY_HANDBACK_HANDBACK_H
#define APPS_FACTORY_HANDBACK_HANDBACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/rt/evhandback/evhandback.h"
#include "lib/rt/evhost/evhost.h"

enum { HANDBACK_CAN = 0, HANDBACK_CANNOT = 1, HANDBACK_USAGE = 2 };

enum { HANDBACK_LEDGER = 1, HANDBACK_TASKS = 2, HANDBACK_PRESSES = 3, HANDBACK_QUESTIONS = 3 };

enum { HANDBACK_PAYLOAD_BYTES = 131072, HANDBACK_LEAST_RECORDS = 1000, HANDBACK_PATH_BYTES = 1024, HANDBACK_HELD_BYTES = 8192 };

typedef struct handback_plan {
    const evhost_config *host;
    const evhost_input *inputs;
    const evhost_skip_kind *skips;
    uint32_t input_count;
    uint32_t again_count;
    uint16_t skip_count;
} handback_plan;

typedef struct handback_side {
    const evhost_config *base;
    evhandback_open_args args;
    evhost_skip_kind skips[EVHOST_MAX_SKIPPED_KINDS];
    evhost host;
    evhost_config config;
    evhost_report report;
    posix_clock_t clock;
    rawfile_guard guard;
    char held[HANDBACK_HELD_BYTES];
    bool locked;
    bool restarted;
} handback_side;

typedef struct handback_peer {
    pproc_t process;
    posix_clock_t clock;
    evhost_skipped skipped[EVHOST_MAX_SKIPPED_KINDS];
    uint32_t answer_ms;
    uint16_t max_reason;
    bool broken;
    bool ended_well;
} handback_peer;

typedef struct handback_paths {
    const char *old_program;
    const char *source;
    const char *work;
    uint64_t least_records;
    uint32_t answer_ms;
} handback_paths;

extern const handback_plan handback_today;

__attribute__((warn_unused_result)) bool handback_side_init(handback_side *side, const evhost_config *host);
__attribute__((warn_unused_result)) evhandback_program handback_side_program(handback_side *side);
__attribute__((warn_unused_result)) bool handback_answer(const evhost *host, uint16_t question, evhandback_answer *answer);

__attribute__((warn_unused_result)) int32_t handback_serve(const handback_plan *plan, const char *work);
__attribute__((warn_unused_result)) bool handback_peer_start(handback_peer *peer, const handback_paths *paths);
void handback_peer_end(handback_peer *peer);
__attribute__((warn_unused_result)) evhandback_program handback_peer_program(handback_peer *peer);

__attribute__((warn_unused_result)) evhandback_verdict handback_check(const handback_plan *plan, const handback_paths *paths, evhandback_report *report);
__attribute__((warn_unused_result)) const char *handback_held_words(void);
__attribute__((warn_unused_result)) const char *handback_kind_name(const ev_application *application, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) bool handback_say(FILE *out, const handback_plan *plan, const evhandback_report *report, const char *held);
__attribute__((warn_unused_result)) int32_t handback_main(const handback_plan *plan, int32_t count, char *const *words);

#endif
