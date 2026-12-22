#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_said/src/run_said_glue.h"
#include "systems/factory_work/run/steps/steps.h"

enum { HEX_PER_BYTE = 2, HEX_NIBBLE_BITS = 4, HEX_NIBBLE_MASK = 15 };

static const char said_words[] = "factory-saidhooks";

enum { SAID_PROGRAM_BYTES = 12, SAID_CWD_BYTES = 5, SAID_HASH_TEXT = SAID_HASH_BYTES * HEX_PER_BYTE + 1 };

enum { SAID_TAIL_BYTES = SAID_PROGRAM_BYTES + SAID_CWD_BYTES + SAID_HASH_TEXT };

_Static_assert(sizeof said_words == SAID_PROGRAM_BYTES + SAID_CWD_BYTES + 1, "the program and its directory");

static void send_unread(ev_out *out, uint64_t run_id, uint8_t status) {
    run_said_ready ready = {.run_id = run_id, .status = status};
    (void)run_said_emit_ready(out, &ready);
}

static uint32_t list_bytes(const run_said_slot *slot) {
    uint32_t kept = slot->chunks < SAID_CHUNKS_MAX ? slot->chunks : SAID_CHUNKS_MAX;
    return SAID_LIST_HEAD + kept * SAID_HASH_BYTES;
}

static void write_list(const run_said_slot *slot, bool ended, unsigned char *into) {
    uint32_t kept = slot->chunks < SAID_CHUNKS_MAX ? slot->chunks : SAID_CHUNKS_MAX;
    said_list_head head = {.mark = said_list_mark, .chunks = kept & UINT16_MAX, .whole = kept == slot->chunks ? 1u : 0u,
                           .ended = ended ? 1u : 0u};
    memcpy(into, &head, sizeof head);
    for (uint32_t index = 0; index < kept; index++) {
        uint32_t place = (slot->chunks - kept + index) % SAID_CHUNKS_MAX;
        memcpy(into + SAID_LIST_HEAD + (size_t)index * SAID_HASH_BYTES, slot->hashes[place], SAID_HASH_BYTES);
    }
}

static void send_list(const ev_view *view, const run_said_slot *slot, bool ended, ev_out *out) {
    const run_table *runs = run_said_read_runs(view);
    uint64_t stream = steps_id(slot->run_id, STEPS_SAID);
    io_blob_part part = {.stream = stream, .bytes = list_bytes(slot)};
    io_blob_close ending = {.stream = stream, .parts = 1, .bytes = part.bytes};
    unsigned char *rest;
    if (runs == NULL || stream == 0u) return;
    part.starts = runs->starts;
    ending.starts = runs->starts;
    rest = run_said_emit_part(out, &part, part.bytes);
    if (rest == NULL) return;
    write_list(slot, ended, rest);
    ev_commit(out);
    (void)run_said_emit_close(out, &ending);
}

static void write_tail(unsigned char *tail, const uint8_t *hash) {
    static const char digits[] = "0123456789abcdef";
    unsigned char *text = tail + SAID_PROGRAM_BYTES + SAID_CWD_BYTES;
    memcpy(tail, said_words, sizeof said_words - 1u);
    for (size_t index = 0; index < SAID_HASH_BYTES; index++) {
        text[index * HEX_PER_BYTE] = (unsigned char)digits[hash[index] >> HEX_NIBBLE_BITS];
        text[index * HEX_PER_BYTE + 1u] = (unsigned char)digits[hash[index] & HEX_NIBBLE_MASK];
    }
    text[SAID_HASH_TEXT - 1] = 0;
}

static uint64_t task_of(const run_table *runs, uint64_t run_id) {
    const run_slot *run = runs == NULL ? NULL : run_keep_find(runs, run_id);
    return run == NULL ? 0u : run->task_id;
}

static void send_program(const ev_view *view, uint64_t run_id, const uint8_t *hash, ev_out *out) {
    run_wanted want = {.run_id = steps_id(run_id, STEPS_SAID), .task_id = task_of(run_said_read_runs(view), run_id),
                       .wall_limit_ms = RUN_SAID_WALL_MS, .arg_count = 1, .program_bytes = SAID_PROGRAM_BYTES,
                       .cwd_bytes = SAID_CWD_BYTES, .args_bytes = SAID_HASH_TEXT, .stream_mask = PROC_STREAM_MASK_MAX};
    unsigned char *tail = run_said_emit_wanted(out, &want, SAID_TAIL_BYTES);
    if (tail == NULL) return;
    write_tail(tail, hash);
    ev_commit(out);
}

void run_said_on_blob(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out) {
    const run_said_table *table = run_said_read_table(view);
    uint64_t run_id = steps_run(event->stream);
    (void)head;
    if (event->source != IO_SOURCE_PARTS || !steps_is(event->stream, STEPS_SAID, STEPS_SAID)) return;
    if (run_said_index(table, run_id, RUN_SAID_SLOT_STORING) >= RUN_SAID_SLOTS) return;
    if (event->outcome != IO_STORED_OK) {
        send_unread(out, run_id, RUN_SAID_UNREAD);
        return;
    }
    send_program(view, run_id, event->hash, out);
}

static bool is_reading(const ev_view *view, uint64_t step_id) {
    if (!steps_is(step_id, STEPS_SAID, STEPS_SAID)) return false;
    return run_said_index(run_said_read_table(view), steps_run(step_id), RUN_SAID_SLOT_READING) < RUN_SAID_SLOTS;
}

void run_said_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    run_said_ready ready = {.run_id = steps_run(event->run_id)};
    const unsigned char *bytes;
    uint32_t len = 0;
    said_text said;
    (void)head;
    if (event->stream != PROC_STREAM_STDOUT || event->index != 0u || !is_reading(view, event->run_id)) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || len != event->length || !said_open((core_str_t){(const char *)bytes, len}, &said)) return;
    ready.bytes = len;
    ready.message_bytes = said.facts.message_bytes;
    ready.commands = said.facts.commands;
    ready.failed = said.facts.failed;
    ready.message = said.facts.message;
    ready.status = said.facts.whole == 1u ? RUN_SAID_WHOLE : RUN_SAID_PART;
    memcpy(ready.hash, event->hash, sizeof ready.hash);
    (void)run_said_emit_ready(out, &ready);
}

static void end_step(const ev_view *view, uint64_t step_id, uint8_t status, ev_out *out) {
    if (is_reading(view, step_id)) send_unread(out, steps_run(step_id), status);
}

typedef struct run_said_end {
    uint64_t run_id;
    uint32_t chunks;
    uint8_t truncated;
} run_said_end;

static void end_run(const ev_view *view, const run_said_end *end, ev_out *out) {
    const run_said_table *table = run_said_read_table(view);
    uint32_t index = run_said_index(table, end->run_id, RUN_SAID_SLOT_RUNNING);
    bool cut = (end->truncated & (PROC_CUT_STDOUT | PROC_LOST_STDOUT)) != 0;
    if (index >= RUN_SAID_SLOTS) {
        end_step(view, end->run_id, RUN_SAID_UNREAD, out);
        return;
    }
    send_list(view, &table->slots[index], table->slots[index].broken == 0u && table->slots[index].chunks == end->chunks && !cut, out);
}

void run_said_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    run_said_end end = {.run_id = event->run_id, .chunks = event->stdout_chunks, .truncated = event->output_truncated};
    (void)head;
    end_run(view, &end, out);
}

void run_said_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    run_said_end end = {.run_id = event->run_id, .chunks = event->stdout_chunks, .truncated = event->output_truncated};
    (void)head;
    end_run(view, &end, out);
}

void run_said_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    run_said_end end = {.run_id = event->run_id, .chunks = event->stdout_chunks, .truncated = event->output_truncated};
    (void)head;
    end_run(view, &end, out);
}

void run_said_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    run_said_end end = {.run_id = event->run_id, .truncated = PROC_LOST_STDOUT};
    (void)head;
    end_run(view, &end, out);
}

void run_said_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, RUN_SAID_UNREAD, out);
}

void run_said_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    end_step(view, event->run_id, RUN_SAID_BUSY, out);
}

void run_said_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    uint8_t status = event->reason == RUN_LOST_RESTARTED ? RUN_SAID_RESTARTED : RUN_SAID_UNREAD;
    (void)head;
    if (run_said_index(run_said_read_table(view), event->run_id, RUN_SAID_SLOT_RUNNING) < RUN_SAID_SLOTS) send_unread(out, event->run_id, status);
    else end_step(view, event->run_id, status, out);
}

void run_said_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const run_said_table *table = run_said_read_table(view);
    (void)head;
    (void)event;
    for (uint32_t index = 0; index < RUN_SAID_SLOTS; index++) {
        const run_said_slot *slot = &table->slots[index];
        if (slot->state == RUN_SAID_SLOT_STORING) send_unread(out, slot->run_id, RUN_SAID_RESTARTED);
    }
}
