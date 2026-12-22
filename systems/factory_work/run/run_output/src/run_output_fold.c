#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_output/src/run_output_internal.h"

bool run_output_stream_ok(uint8_t stream) {
    return stream >= PROC_STREAM_STDOUT && stream <= PROC_STREAM_STDERR;
}

uint32_t run_output_slot(const run_output_index *outputs, uint64_t run_id) {
    if (outputs == NULL) return RUN_OUTPUT_RUNS;
    for (uint32_t index = 0; index < RUN_OUTPUT_RUNS; index++) {
        const run_output_log *log = &outputs->logs[index];
        if (log->order != 0u && log->run_id == run_id) return index;
    }
    return RUN_OUTPUT_RUNS;
}

uint32_t run_output_room(const run_output_index *outputs) {
    uint32_t room = 0;
    if (outputs == NULL) return 0;
    for (uint32_t index = 0; index < RUN_OUTPUT_RUNS; index++) {
        if (outputs->logs[index].order == 0u) return index;
        if (outputs->logs[index].order < outputs->logs[room].order) room = index;
    }
    return room;
}

const run_output_log *run_output_find(const run_output_index *outputs, uint64_t run_id) {
    uint32_t slot = run_output_slot(outputs, run_id);
    return slot < RUN_OUTPUT_RUNS ? &outputs->logs[slot] : NULL;
}

uint64_t run_output_total(const run_output_stream *stream) {
    uint64_t total;
    if (stream == NULL) return 0;
    total = stream->kept_from;
    for (uint32_t index = 0; index < stream->count; index++) total += stream->chunks[index].lines;
    if (stream->count > 0u && stream->chunks[stream->count - 1u].open != 0u) total++;
    return total;
}

uint64_t run_output_indexed_lines(const run_output_log *log) {
    uint64_t lines = 0;
    for (uint32_t index = 0; index < RUN_OUTPUT_STREAMS; index++) {
        lines += run_output_total(&log->streams[index]) - log->streams[index].kept_from;
    }
    return lines;
}

uint32_t run_output_indexed_chunks(const run_output_log *log) {
    uint32_t chunks = 0;
    for (uint32_t index = 0; index < RUN_OUTPUT_STREAMS; index++) chunks += log->streams[index].count;
    return chunks;
}

static void shift(run_output_stream *stream) {
    if (stream->count == 0u) return;
    stream->kept_from += stream->chunks[0].lines;
    stream->dropped_chunks++;
    stream->count--;
    memmove(&stream->chunks[0], &stream->chunks[1], stream->count * sizeof stream->chunks[0]);
    memset(&stream->chunks[stream->count], 0, sizeof stream->chunks[0]);
}

static void append(run_output_stream *stream, const run_output_indexed *event) {
    run_output_chunk *row;
    if (stream->count >= RUN_OUTPUT_CHUNKS) shift(stream);
    row = &stream->chunks[stream->count];
    memcpy(row->hash, event->hash, sizeof row->hash);
    row->lines = event->lines;
    row->open = event->open;
    row->missing = event->missing;
    stream->count++;
}

static run_output_log *claim(run_output_index *outputs, uint64_t run_id) {
    uint32_t slot = run_output_slot(outputs, run_id);
    run_output_log *log;
    if (slot < RUN_OUTPUT_RUNS) return &outputs->logs[slot];
    log = &outputs->logs[run_output_room(outputs)];
    memset(log, 0, sizeof *log);
    outputs->next_order++;
    log->run_id = run_id;
    log->order = outputs->next_order;
    return log;
}

void run_output_index_on_indexed(run_output_index *outputs, const ev_head *head, const run_output_indexed *event) {
    (void)head;
    if (!run_output_stream_ok(event->stream)) return;
    append(&claim(outputs, event->run_id)->streams[event->stream - 1u], event);
}

void run_output_index_on_dropped(run_output_index *outputs, const ev_head *head, const run_output_dropped *event) {
    uint32_t slot = run_output_slot(outputs, event->run_id);
    (void)head;
    if (slot >= RUN_OUTPUT_RUNS) return;
    if (event->reason == RUN_OUTPUT_DROP_RUN) {
        memset(&outputs->logs[slot], 0, sizeof outputs->logs[slot]);
        outputs->dropped++;
    } else if (run_output_stream_ok(event->stream)) {
        shift(&outputs->logs[slot].streams[event->stream - 1u]);
    }
}
