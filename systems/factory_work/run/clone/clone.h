#ifndef SYSTEMS_FACTORY_WORK_RUN_CLONE_CLONE_H
#define SYSTEMS_FACTORY_WORK_RUN_CLONE_CLONE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    CLONE_STEPS = 9,
    CLONE_HEX_BYTES = 40,
    CLONE_SIZE_DIGITS = 19,
    CLONE_DECIMAL = 10,
    CLONE_STEP_SHIFT = 56,
    CLONE_MARK_SHIFT = 62,
    CLONE_STEP_FIELD = 63,
    CLONE_FOLLOW_FIRST_FIELD = 43,
    CLONE_FOLLOW_LAST_FIELD = 44
};

typedef enum clone_step {
    CLONE_STEP_COPY = 0,
    CLONE_STEP_SPARSE = 1,
    CLONE_STEP_SWITCH = 2,
    CLONE_STEP_UNREMOTE = 3,
    CLONE_STEP_BASE = 4,
    CLONE_STEP_SIZE = 5,
    CLONE_STEP_GATE = 6,
    CLONE_STEP_APPLY = 7,
    CLONE_STEP_DIFF = 8
} clone_step;

extern const char *const clone_programs[CLONE_STEPS];
extern const char clone_head[];

__attribute__((warn_unused_result)) bool clone_hex_ok(const char *hex, size_t len);
__attribute__((warn_unused_result)) bool clone_size_of(const unsigned char *bytes, size_t len, uint64_t *size);
__attribute__((warn_unused_result)) bool clone_run_id_ok(uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t clone_step_id(uint64_t run_id, uint8_t step);
__attribute__((warn_unused_result)) bool clone_is_step(uint64_t run_id);
__attribute__((warn_unused_result)) uint8_t clone_step_of(uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t clone_target_of(uint64_t run_id);

#endif
