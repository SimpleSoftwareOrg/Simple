#ifndef LIB_RT_EVHANDBACK_EVHANDBACK_H
#define LIB_RT_EVHANDBACK_EVHANDBACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVHANDBACK_MIN_BUFFER_BYTES = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    EVHANDBACK_MAX_UNKNOWN_REASONS = 16,
    EVHANDBACK_MAX_QUESTIONS = 16,
    EVHANDBACK_ANSWER_BYTES = 64,
    EVHANDBACK_MAX_RUN_CALLS = 1024
};

typedef enum {
    EVHANDBACK_CAN_GO_BACK = 0,
    EVHANDBACK_NOT_PROVEN,
    EVHANDBACK_CANNOT_OPEN,
    EVHANDBACK_CANNOT_READ,
    EVHANDBACK_DIFFERENT,
    EVHANDBACK_ARG,
    EVHANDBACK_IO
} evhandback_verdict;

typedef enum {
    EVHANDBACK_SIDE_NONE = 0,
    EVHANDBACK_SIDE_NEW,
    EVHANDBACK_SIDE_OLD
} evhandback_side;

typedef enum {
    EVHANDBACK_PHASE_NONE = 0,
    EVHANDBACK_PHASE_ARGS,
    EVHANDBACK_PHASE_SCAN_SOURCE,
    EVHANDBACK_PHASE_INPUTS,
    EVHANDBACK_PHASE_COPY,
    EVHANDBACK_PHASE_NEW_OPEN,
    EVHANDBACK_PHASE_NEW_PUSH,
    EVHANDBACK_PHASE_NEW_RUN,
    EVHANDBACK_PHASE_NEW_LOOK,
    EVHANDBACK_PHASE_SCAN_WORK,
    EVHANDBACK_PHASE_OLD_OPEN,
    EVHANDBACK_PHASE_OLD_PUSH,
    EVHANDBACK_PHASE_OLD_RUN,
    EVHANDBACK_PHASE_OLD_LOOK
} evhandback_phase;

typedef struct evhandback_open_args {
    ports_kfs_t files;
    core_str_t file_name;
    evhost_skip_rule skip_rule;
    const evhost_skip_kind *skip_kinds;
    uint16_t skip_kind_count;
} evhandback_open_args;

typedef struct evhandback_open_result {
    evhost_rc result;
    const evhost_skipped *skipped_kinds;
    uint16_t skipped_kind_count;
    bool more_skipped_kinds;
    uint64_t skipped;
    uint16_t future_systems;
    uint16_t ahead_catalogs;
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
} evhandback_open_result;

typedef struct evhandback_answer {
    uint64_t value;
    uint32_t bytes;
    unsigned char data[EVHANDBACK_ANSWER_BYTES];
} evhandback_answer;

typedef struct evhandback_program {
    void *context;
    uint16_t max_reason;
    evhost_rc (*open)(void *context, const evhandback_open_args *args, evhandback_open_result *result);
    evhost_rc (*push)(void *context, const evhost_input *input);
    evhost_rc (*run)(void *context, evhost_ran *ran);
    bool (*look)(void *context, uint16_t question, evhandback_answer *answer);
    void (*close)(void *context);
} evhandback_program;

typedef struct evhandback_unknown_reason {
    uint16_t reason;
    uint16_t reserved;
    uint32_t padding;
    uint64_t count;
} evhandback_unknown_reason;

typedef struct evhandback_config {
    const evhandback_program *new_program;
    const evhandback_program *old_program;
    ports_kfs_t source_files;
    core_str_t source_name;
    ports_kfs_t work_files;
    core_str_t work_name;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    const evhost_input *inputs;
    uint32_t input_count;
    uint32_t min_inputs;
    uint32_t again_count;
    uint64_t min_source_records;
    const evhost_skip_kind *skip_kinds;
    uint16_t skip_kind_count;
    const uint16_t *questions;
    uint16_t question_count;
} evhandback_config;

typedef struct evhandback_report {
    evhandback_verdict verdict;
    evhandback_side failed_side;
    evhandback_phase phase;
    evhost_rc host_result;
    rawfile_rc file_result;
    bool malformed_refusal;
    bool more_skipped_kinds;
    bool more_unknown_reasons;
    uint16_t system;
    uint16_t future_systems;
    uint16_t ahead_catalogs;
    uint16_t skipped_kind_count;
    uint16_t unknown_reason_count;
    uint16_t question;
    uint32_t input_index;
    uint32_t new_bytes;
    uint32_t old_bytes;
    uint64_t seq;
    uint64_t offset;
    uint64_t source_records;
    uint64_t work_records;
    uint64_t skipped;
    uint64_t unknown_refusals;
    uint64_t new_value;
    uint64_t old_value;
    evhost_skipped skipped_kinds[EVHOST_MAX_SKIPPED_KINDS];
    evhandback_unknown_reason unknown_reasons[EVHANDBACK_MAX_UNKNOWN_REASONS];
} evhandback_report;

typedef struct evhandback_answers {
    evhandback_answer items[EVHANDBACK_MAX_QUESTIONS];
} evhandback_answers;

__attribute__((warn_unused_result)) evhandback_verdict evhandback_check(const evhandback_config *config, evhandback_answers *saved_answers,
                                                                        evhandback_report *report);
__attribute__((warn_unused_result)) const char *evhandback_verdict_name(evhandback_verdict verdict);

#endif
