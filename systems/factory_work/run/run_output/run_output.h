#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_OUTPUT_RUN_OUTPUT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_OUTPUT_RUN_OUTPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum {
    RUN_OUTPUT_RUNS = 8,
    RUN_OUTPUT_CHUNKS = 48,
    RUN_OUTPUT_STREAMS = 2,
    RUN_OUTPUT_UTF8_MAX = 4,
    RUN_OUTPUT_SCRATCH_BYTES = RUN_OUTPUT_TEXT_MAX
};

typedef struct run_output_chunk {
    uint8_t hash[RUN_OUTPUT_HASH_BYTES];
    uint32_t lines;
    uint8_t open;
    uint8_t missing;
    uint8_t reserved[2];
} run_output_chunk;

typedef struct run_output_stream {
    uint64_t kept_from;
    uint32_t dropped_chunks;
    uint32_t count;
    run_output_chunk chunks[RUN_OUTPUT_CHUNKS];
} run_output_stream;

typedef struct run_output_log {
    uint64_t run_id;
    uint64_t order;
    run_output_stream streams[RUN_OUTPUT_STREAMS];
} run_output_log;

typedef struct run_output_index {
    uint64_t next_order;
    uint32_t dropped;
    uint32_t reserved;
    run_output_log logs[RUN_OUTPUT_RUNS];
} run_output_index;

typedef struct run_output_text {
    unsigned char *bytes;
    uint32_t cap;
    uint32_t used;
    uint32_t line_start;
    uint8_t pending[RUN_OUTPUT_UTF8_MAX];
    uint8_t pending_len;
    uint8_t need;
    uint8_t low;
    uint8_t high;
    uint8_t escape;
    bool long_line;
} run_output_text;

_Static_assert(sizeof(run_output_chunk) == 40, "an output chunk row is 40 bytes");
_Static_assert(sizeof(run_output_stream) == 1936, "an output stream is 1,936 bytes");
_Static_assert(sizeof(run_output_log) == 3888, "an output log is 3,888 bytes");
_Static_assert(sizeof(run_output_index) == 31120, "the output index is 31,120 bytes");

typedef struct run_output_state {
    run_output_index index;
} run_output_state;

extern const ev_module run_output_module;

__attribute__((warn_unused_result)) uint32_t run_output_slot(const run_output_index *outputs, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_output_room(const run_output_index *outputs);
__attribute__((warn_unused_result)) const run_output_log *run_output_find(const run_output_index *outputs, uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t run_output_total(const run_output_stream *stream);
__attribute__((warn_unused_result)) uint64_t run_output_next(const run_output_stream *stream, uint64_t first);
__attribute__((warn_unused_result)) uint64_t run_output_indexed_lines(const run_output_log *log);
__attribute__((warn_unused_result)) uint32_t run_output_indexed_chunks(const run_output_log *log);

void run_output_text_start(run_output_text *text, unsigned char *bytes, uint32_t cap);
void run_output_text_byte(run_output_text *text, uint8_t byte);
void run_output_text_end(run_output_text *text, bool cut);

#endif
