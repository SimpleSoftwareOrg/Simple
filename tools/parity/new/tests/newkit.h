#ifndef TOOLS_PARITY_NEW_TESTS_NEWKIT_H
#define TOOLS_PARITY_NEW_TESTS_NEWKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "tools/parity/new/parity_new.h"

enum { NEWKIT_LINE_BYTES = 1048576, NEWKIT_FRONT = 4, NEWKIT_VENUE = 1 };

typedef struct newkit_record {
    uint16_t system;
    uint16_t kind;
    uint32_t missed;
    int64_t time_us;
} newkit_record;

typedef bool (*newkit_read_fn)(void *context, core_str_t path, core_buf_t *into);

typedef struct newkit_icash {
    const char *text;
    const char *venue;
    newkit_read_fn read;
    const char *crash_service;
    const char *crash_operation;
    uint64_t crash_at;
    parity_new_serve_fn serve;
    uint32_t services;
} newkit_icash;

parity_new_runner *newkit_runner(void);
bool newkit_fresh_files(void);
ports_kfs_t newkit_files(void);
void newkit_prepare(void);
parity_new_rc newkit_run(const char *text);
parity_new_rc newkit_run_again(const char *text);
parity_new_rc newkit_play_icash(const newkit_icash *play);
parity_new_rc newkit_play_icash_again(const newkit_icash *play);
core_str_t newkit_exchanges(void);
void newkit_forget_exchanges(void);
parity_new_rc newkit_run_icash(const char *text, const char *venue, newkit_read_fn read);
const char *newkit_transcript(void);
const char *newkit_line(uint32_t step);
bool newkit_line_starts(uint32_t step, const char *start);
bool newkit_line_holds(uint32_t step, const char *needle);
size_t newkit_file_bytes(void);
size_t newkit_records(uint16_t system, uint16_t kind, newkit_record *records, size_t capacity);


#endif
