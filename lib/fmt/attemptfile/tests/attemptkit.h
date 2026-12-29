#ifndef LIB_FMT_ATTEMPTFILE_TESTS_ATTEMPTKIT_H
#define LIB_FMT_ATTEMPTFILE_TESTS_ATTEMPTKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/attemptfile/attemptfile.h"

typedef struct attemptkit_file {
    size_t len;
    uint8_t bytes[ATTEMPTFILE_CLOSED_BYTES + 1];
} attemptkit_file;

enum { ATTEMPTKIT_SPEC = 0, ATTEMPTKIT_STARTED, ATTEMPTKIT_END, ATTEMPTKIT_CLOSED, ATTEMPTKIT_RECORDS };

typedef struct attemptkit_records {
    attemptfile_spec spec;
    attemptfile_started started;
    attemptfile_end end;
    attemptfile_closed closed;
} attemptkit_records;

__attribute__((warn_unused_result)) size_t attemptkit_length(uint32_t record);
void attemptkit_sample(attemptkit_records *records);
__attribute__((warn_unused_result)) bool attemptkit_write(attemptkit_file *file, const attemptkit_records *records, uint32_t record);
__attribute__((warn_unused_result)) bool attemptkit_read(const attemptkit_file *file, attemptkit_records *records, uint32_t record);
__attribute__((warn_unused_result)) bool attemptkit_seal(attemptkit_file *file);
__attribute__((warn_unused_result)) bool attemptkit_zeros(const attemptkit_records *records, uint32_t record);

#endif
