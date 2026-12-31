#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

static const char run_disk_program[] = "factory-disk-watch";
static const char run_disk_cwd[] = "hooks";
static const char run_disk_seconds[] = "900";
static const char run_disk_at_once[] = "0";
static const char run_disk_none[] = "none";

run_disk_scratch *run_disk_begin(const ev_view *view, ev_out *out) {
    uint32_t bytes = 0u;
    run_disk_scratch *scratch = ev_scratch(out, &bytes);
    const run_disk_state *before = run_disk_read_state(view);
    const run_ledger_book *ledger = run_disk_read_ledger(view);
    if (scratch == NULL || bytes < sizeof *scratch || before == NULL || ledger == NULL) return NULL;
    memcpy(&scratch->state, before, sizeof scratch->state);
    scratch->ledger = ledger;
    scratch->same_count = 0u;
    scratch->free_sent = 0u;
    scratch->answers = 0u;
    scratch->found_sent = 0u;
    return scratch;
}

clockwake_need run_disk_need_view(const ev_view *view, int64_t time_us) {
    (void)time_us;
    return run_disk_need(run_disk_read_state(view));
}

const clockwake_probe run_disk_clock_probe = {
    .selector = "run.disk",
    .wake_offset = offsetof(run_disk_state, look) + offsetof(run_disk_look, wake_s),
    .need = run_disk_need_view,
};

static bool build_look_list(run_disk_scratch *scratch, int64_t now_us, core_str_t *list_out) {
    disk_look_ask ask = {
        .book = &scratch->state.book,
        .room = scratch->due_room,
        .now_us = now_us,
        .last_read_us = scratch->state.look.last_read_us,
    };
    disk_look_plan plan = {0};
    core_buf_t buf;
    *list_out = core_str_from_cstr(run_disk_none);
    if (run_disk_learns(&scratch->state.look)) return true;
    if (!core_buf_init(&buf, scratch->list_text, sizeof scratch->list_text)) return false;
    if (!disk_look_write(&ask, &buf, &plan)) return false;
    *list_out = core_buf_str(&buf);
    return true;
}

static unsigned char *put_part(unsigned char *rest, core_str_t part) {
    memcpy(rest, part.ptr, part.len);
    return rest + part.len;
}

static unsigned char *put_word(unsigned char *rest, core_str_t word) {
    unsigned char *end = put_part(rest, word);
    *end = 0u;
    return end + 1u;
}

enum { RUN_DISK_ARGS = 2 };

static void put_last(unsigned char *rest, core_str_t text) {
    memcpy(rest, text.ptr, text.len);
    rest[text.len] = 0u;
}

bool run_disk_send_ask(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    core_str_t program = core_str_from_cstr(run_disk_program);
    core_str_t cwd = core_str_from_cstr(run_disk_cwd);
    core_str_t life = core_str_from_cstr(run_disk_learns(&scratch->state.look) ? run_disk_at_once : run_disk_seconds);
    core_str_t list = {0};
    run_wanted want = {.run_id = steps_id(head->seq, STEPS_DISK), .wall_limit_ms = RUN_DISK_STEP_WALL_MS,
                       .arg_count = RUN_DISK_ARGS, .stream_mask = RUN_DISK_STREAMS};
    unsigned char *rest;
    if (want.run_id == 0u || !build_look_list(scratch, head->time_us, &list)) return false;
    want.program_bytes = core_at_most_u16(program.len, UINT16_MAX);
    want.cwd_bytes = core_at_most_u16(cwd.len, UINT16_MAX);
    want.args_bytes = core_at_most_u32(life.len + list.len + RUN_DISK_ARGS, UINT32_MAX);
    rest = run_disk_emit_wanted(out, &want, want.args_bytes + want.program_bytes + want.cwd_bytes);
    if (rest == NULL) return false;
    rest = put_part(put_part(rest, program), cwd);
    put_last(put_word(rest, life), list);
    ev_commit(out);
    return true;
}

void run_disk_send_free(ev_out *out, run_disk_scratch *scratch, const ev_head *head, const run_disk_free *record) {
    const void *path = scratch->line.path;
    unsigned char *rest = run_disk_emit_free(out, record, record->path_bytes);
    if (rest == NULL) return;
    if (record->state == RUN_DISK_STATE_GONE) path = scratch->state.book.roots[record->root].path;
    memcpy(rest, path, record->path_bytes);
    run_disk_state_on_free(&scratch->state, head, record, (ev_bytes){.bytes = rest, .len = record->path_bytes});
    ev_commit(out);
}

void run_disk_send_size(ev_out *out, run_disk_scratch *scratch, const ev_head *head, const run_disk_size *record) {
    unsigned char *rest = run_disk_emit_size(out, record, record->name_bytes);
    if (rest == NULL) return;
    if (record->name_bytes > 0u) memcpy(rest, scratch->line.name, record->name_bytes);
    run_disk_state_on_size(&scratch->state, head, record, (ev_bytes){.bytes = rest, .len = record->name_bytes});
    ev_commit(out);
}

void run_disk_send_same(ev_out *out, run_disk_scratch *scratch, const ev_head *head) {
    run_disk_same same = {.records = scratch->same_count};
    uint32_t bytes = scratch->same_count * RUN_DISK_SEEN_BYTES;
    unsigned char *rest;
    if (scratch->same_count == 0u) return;
    rest = run_disk_emit_same(out, &same, bytes);
    if (rest == NULL) return;
    memcpy(rest, scratch->same, bytes);
    run_disk_state_on_same(&scratch->state, head, &same, (ev_bytes){.bytes = rest, .len = bytes});
    ev_commit(out);
}
