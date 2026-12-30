#ifndef LIB_DRV_VERSTORE_TESTS_VERSTORE_KIT_H
#define LIB_DRV_VERSTORE_TESTS_VERSTORE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/verstore/verstore.h"
#include "lib/sim/simfs/simfs.h"

enum { VERBENCH_PROGRAMS = 4, VERBENCH_PROGRAM_BYTES = 70000, VERBENCH_FILES = 40, VERBENCH_CONTENT = 524288 };

enum { VERBENCH_STORAGE = VERBENCH_CONTENT + 65536, VERBENCH_JOURNAL = 16384, VERBENCH_WHO = 7, VERBENCH_NONE = VERBENCH_PROGRAMS };

typedef struct verbench {
    _Alignas(16) uint8_t storage[VERBENCH_STORAGE];
    simfs_t disk;
    verstore store;
    char programs[VERBENCH_PROGRAMS][VERBENCH_PROGRAM_BYTES];
    uint8_t digests[VERBENCH_PROGRAMS][SHA256_BYTES];
    verstore_version rows[VERBENCH_FILES];
    char journal[VERBENCH_JOURNAL + 1];
    char bytes[VERSTORE_FILE_BYTES];
    uint64_t now_ms;
} verbench;

__attribute__((warn_unused_result)) bool verbench_open(verbench *bench);
__attribute__((warn_unused_result)) bool verbench_again(verbench *bench);
__attribute__((warn_unused_result)) bool verbench_fault(verbench *bench, simfs_fault_kind_t kind, uint64_t step);

__attribute__((warn_unused_result)) core_str_t verbench_program(const verbench *bench, size_t which);
__attribute__((warn_unused_result)) verstore_rc verbench_put(verbench *bench, size_t which);
__attribute__((warn_unused_result)) verstore_note verbench_note(verbench *bench, verstore_act act, size_t which);
__attribute__((warn_unused_result)) verstore_rc verbench_change(verbench *bench, size_t current, size_t kept);

__attribute__((warn_unused_result)) size_t verbench_current(verbench *bench);
__attribute__((warn_unused_result)) bool verbench_starts(verbench *bench, size_t which);
__attribute__((warn_unused_result)) verstore_version verbench_row(verbench *bench, size_t which);

__attribute__((warn_unused_result)) bool verbench_write(verbench *bench, const char *name, core_str_t bytes);
__attribute__((warn_unused_result)) bool verbench_spoil(verbench *bench, size_t which);
__attribute__((warn_unused_result)) bool verbench_erase(verbench *bench, size_t which);
__attribute__((warn_unused_result)) core_str_t verbench_name(const verbench *bench, size_t which, char text[VERSTORE_ROW_BYTES]);
__attribute__((warn_unused_result)) bool verbench_forge(verbench *bench, core_str_t rest);
__attribute__((warn_unused_result)) const char *verbench_journal(verbench *bench);
__attribute__((warn_unused_result)) size_t verbench_lines(verbench *bench, const char *part);

#endif
