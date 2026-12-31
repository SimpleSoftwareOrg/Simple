#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/run_names/run_names.h"
#include "systems/factory_work/run/run_publish/src/run_publish_send.h"

enum { TAIL_HASHES = 3, TAIL_NAMES_MAX = 28 };

_Static_assert(TAIL_NAMES_MAX + TAIL_HASHES * (BRIEF_HASH_HEX + 1) <= RUN_PUBLISH_TAIL_MAX, "the scan names three files");

typedef struct run_publish_tail {
    size_t used;
    size_t program;
    size_t cwd;
    size_t args;
    size_t count;
    unsigned char bytes[RUN_PUBLISH_TAIL_MAX];
} run_publish_tail;

static const char run_publish_dir[] = "publish/";
static const char run_publish_slash[] = "/";
static const char run_publish_end[] = "";

static void tail_put(run_publish_tail *tail, const void *text, size_t len) {
    if (len > RUN_PUBLISH_TAIL_MAX - tail->used) return;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
}

static void tail_number(run_publish_tail *tail, uint64_t number) {
    char digits[RUN_NAMES_DIGITS_MAX];
    tail_put(tail, digits, run_names_decimal(number, digits));
}

static void tail_cwd(run_publish_tail *tail, const run_publish_slot *slot, uint8_t step) {
    if (step == PUBLISH_STEP_REF || step == PUBLISH_STEP_SCAN) {
        tail_put(tail, brief_mirror_dir, strlen(brief_mirror_dir));
        return;
    }
    if (step == PUBLISH_STEP_FIND || step == PUBLISH_STEP_MAKE) {
        tail_put(tail, brief_gh_dir, strlen(brief_gh_dir));
        return;
    }
    tail_put(tail, run_publish_dir, strlen(run_publish_dir));
    tail_number(tail, slot->run_id);
    tail_put(tail, run_publish_slash, strlen(run_publish_slash));
    tail_number(tail, slot->seq);
}

static void tail_hash(run_publish_tail *tail, const uint8_t *hash) {
    char hex[BRIEF_HASH_HEX];
    brief_hex(hash, hex);
    tail_put(tail, hex, sizeof hex);
}

static void tail_name(run_publish_tail *tail, const run_publish_slot *slot) {
    publish_card card = {.run_id = slot->run_id, .issue = slot->issue, .hash = slot->patch};
    char name[PUBLISH_NAME_MAX];
    tail_put(tail, name, publish_name(&card, name, sizeof name));
}

static void tail_word(run_publish_tail *tail, const run_publish_slot *slot, uint8_t step) {
    if (step == PUBLISH_STEP_SWITCH || run_publish_compares(step)) tail_put(tail, slot->base, sizeof slot->base);
    else if (step == PUBLISH_STEP_APPLY) tail_hash(tail, slot->patch);
    else if (step == PUBLISH_STEP_COMMIT || step == PUBLISH_STEP_SCAN) tail_hash(tail, slot->message);
    else if (step == PUBLISH_STEP_MAKE) tail_hash(tail, slot->request);
    else tail_name(tail, slot);
}

static bool has_word(uint8_t step) {
    return step != PUBLISH_STEP_COPY && step != PUBLISH_STEP_HEAD && step != PUBLISH_STEP_FETCHED;
}

static void tail_close(run_publish_tail *tail) {
    tail_put(tail, run_publish_end, sizeof run_publish_end);
    tail->count++;
}

static void tail_more(run_publish_tail *tail, const run_publish_slot *slot, uint8_t step) {
    if (run_publish_compares(step)) {
        tail_put(tail, slot->head, sizeof slot->head);
        tail_close(tail);
    }
    if (step != PUBLISH_STEP_SCAN) return;
    tail_hash(tail, slot->request);
    tail_close(tail);
    tail_hash(tail, slot->patch);
    tail_close(tail);
}

static void tail_build(run_publish_tail *tail, const run_publish_slot *slot, uint8_t step) {
    memset(tail, 0, sizeof *tail);
    tail_put(tail, publish_programs[step], strlen(publish_programs[step]));
    tail->program = tail->used;
    tail_cwd(tail, slot, step);
    tail->cwd = tail->used - tail->program;
    if (!has_word(step)) return;
    tail_word(tail, slot, step);
    tail_close(tail);
    tail_more(tail, slot, step);
    tail->args = tail->used - tail->program - tail->cwd;
}

static uint32_t wall_of(uint8_t step) {
    if (step == PUBLISH_STEP_COPY || step == PUBLISH_STEP_PUSH || step == PUBLISH_STEP_FETCH) return RUN_PUBLISH_LONG_WALL_MS;
    return RUN_PUBLISH_STEP_WALL_MS;
}

void run_publish_send_step(ev_out *out, const run_publish_slot *slot, uint8_t step) {
    run_publish_tail tail;
    run_wanted want;
    unsigned char *rest;
    if (step >= PUBLISH_PROGRAMS || publish_programs[step] == NULL) return;
    want = (run_wanted){.run_id = steps_id(slot->seq, core_at_most_u8(STEPS_PUBLISH_FIRST + step, STEPS_PUBLISH_LAST)),
                        .task_id = slot->run_id, .wall_limit_ms = wall_of(step), .stream_mask = RUN_PUBLISH_STREAMS};
    tail_build(&tail, slot, step);
    want.arg_count = core_at_most_u16(tail.count, RUN_PUBLISH_TAIL_MAX);
    want.program_bytes = core_at_most_u16(tail.program, RUN_PUBLISH_TAIL_MAX);
    want.cwd_bytes = core_at_most_u16(tail.cwd, RUN_PUBLISH_TAIL_MAX);
    want.args_bytes = core_at_most_u32(tail.args, RUN_PUBLISH_TAIL_MAX);
    rest = run_publish_emit_run(out, &want, core_at_most_u32(tail.used, RUN_PUBLISH_TAIL_MAX));
    if (rest == NULL) return;
    memcpy(rest, tail.bytes, tail.used);
    ev_commit(out);
}

void run_publish_send_failed(ev_out *out, const run_publish_slot *slot, uint8_t why) {
    run_publish_failed failed = {.run_id = slot->run_id, .step = slot->step, .reason = why};
    run_publish_emit_failed(out, &failed);
}

void run_publish_send_done(ev_out *out, const run_publish_slot *slot) {
    run_published done = {.run_id = slot->run_id, .issue = slot->issue, .pull = slot->pull};
    memcpy(done.head, slot->head, sizeof done.head);
    run_publish_emit_published(out, &done);
}

void run_publish_send_store(ev_out *out, const run_publish_store *store) {
    uint32_t bytes = 0;
    io_blob_part part;
    io_blob_close ending;
    unsigned char *rest;
    if (!core_narrow_u32(store->len, &bytes) || bytes > IO_BLOB_PART_MAX) return;
    part = (io_blob_part){.starts = store->starts, .stream = store->stream, .index = 0, .bytes = bytes};
    ending = (io_blob_close){.starts = store->starts, .stream = store->stream, .parts = 1, .bytes = store->len};
    rest = run_publish_emit_part(out, &part, part.bytes);
    if (rest == NULL) return;
    memcpy(rest, store->text, store->len);
    ev_commit(out);
    run_publish_emit_close(out, &ending);
}
