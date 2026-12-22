#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_output/src/run_output_internal.h"

static uint32_t newlines_of(const unsigned char *bytes, uint32_t len) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < len; index++) {
        if (bytes[index] == RUN_OUTPUT_NEWLINE) count++;
    }
    return count;
}

static run_output_indexed indexed_of(const ev_view *view, const proc_output_stored *event) {
    run_output_indexed indexed = {.run_id = event->run_id, .index = event->index, .stream = event->stream};
    uint32_t len = 0;
    const unsigned char *bytes = ev_view_blob(view, event->hash, &len);
    memcpy(indexed.hash, event->hash, sizeof indexed.hash);
    if (bytes == NULL || len == 0u || len != event->length) {
        indexed.open = 1;
        indexed.missing = 1;
        return indexed;
    }
    indexed.lines = newlines_of(bytes, len);
    indexed.open = bytes[len - 1u] == RUN_OUTPUT_NEWLINE ? 0u : 1u;
    return indexed;
}

static bool drop_run(const run_output_index *outputs, run_output_dropped *dropped) {
    const run_output_log *room = &outputs->logs[run_output_room(outputs)];
    if (room->order == 0u) return false;
    *dropped = (run_output_dropped){.run_id = room->run_id, .lines = run_output_indexed_lines(room),
                                    .chunks = run_output_indexed_chunks(room), .reason = RUN_OUTPUT_DROP_RUN};
    return true;
}

static bool drop_chunk(const run_output_log *log, uint8_t stream, run_output_dropped *dropped) {
    const run_output_stream *row = &log->streams[stream - 1u];
    if (row->count < RUN_OUTPUT_CHUNKS) return false;
    *dropped = (run_output_dropped){.run_id = log->run_id, .lines = row->chunks[0].lines, .chunks = 1,
                                    .stream = stream, .reason = RUN_OUTPUT_DROP_CHUNK};
    return true;
}

static bool agent_run(uint64_t run_id) {
    return run_id >> RUN_OUTPUT_STEP_SHIFT == 0u;
}

void run_output_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_output_index *outputs = run_output_read_index(view);
    run_output_dropped dropped;
    run_output_indexed indexed;
    const run_output_log *log;
    bool drop;
    (void)head;
    if (outputs == NULL || !agent_run(event->run_id) || !run_output_stream_ok(event->stream)) return;
    indexed = indexed_of(view, event);
    log = run_output_find(outputs, event->run_id);
    drop = log == NULL ? drop_run(outputs, &dropped) : drop_chunk(log, event->stream, &dropped);
    if (drop) (void)run_output_emit_dropped(out, &dropped);
    (void)run_output_emit_indexed(out, &indexed);
}
