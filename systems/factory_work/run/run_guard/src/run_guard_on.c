#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_guard/src/run_guard_glue.h"
#include "systems/factory_work/run/steps/steps.h"

typedef struct run_guard_words {
    char program[sizeof "git-guard" - 1u];
    char folder[sizeof "mirror" - 1u];
    char base[RUN_RESULT_HEX];
    char end;
} run_guard_words;

static const run_guard_words run_guard_plain = {.program = {'g', 'i', 't', '-', 'g', 'u', 'a', 'r', 'd'},
                                                .folder = {'m', 'i', 'r', 'r', 'o', 'r'}};

_Static_assert((int)RUN_PATCH_GUARDED_ROWS_MAX == (int)PATCH_GUARD_ROWS_BYTES, "the event takes every row of the check");

const run_guard_slot *run_guard_find(const run_guard_table *table, uint64_t run_id) {
    if (table == NULL || run_id == 0u) return NULL;
    for (uint32_t index = 0; index < RUN_GUARD_SLOTS; index++) {
        if (table->slots[index].run_id == run_id) return &table->slots[index];
    }
    return NULL;
}

static run_guard_slot *place_for(run_guard_table *table, uint64_t run_id) {
    for (uint32_t index = 0; index < RUN_GUARD_SLOTS; index++) {
        if (run_id != 0u && table->slots[index].run_id == run_id) return &table->slots[index];
    }
    return &table->slots[table->next++ % RUN_GUARD_SLOTS];
}

void run_guard_table_on_ready(run_guard_table *table, const ev_head *head, const run_patch_ready *event, ev_bytes rows) {
    run_guard_slot *slot;
    (void)head;
    if (event->verdict != RUN_PATCH_GOOD || rows.len != event->rows_bytes || rows.len > sizeof slot->rows) return;
    slot = place_for(table, event->run_id);
    memset(slot, 0, sizeof *slot);
    slot->run_id = event->run_id;
    slot->rows_bytes = rows.len;
    slot->files = event->files;
    if (rows.len > 0u) memcpy(slot->rows, rows.bytes, rows.len);
}

void run_guard_on_ready(const ev_view *view, const ev_head *head, const run_patch_ready *event, ev_out *out) {
    const run_ledger_row *row = run_ledger_find(run_guard_read_ledger(view), event->run_id);
    run_guard_words words = run_guard_plain;
    run_wanted want = {.run_id = steps_id(event->run_id, STEPS_GUARD), .task_id = event->run_id, .wall_limit_ms = RUN_GUARD_WALL_MS,
                       .arg_count = 1, .program_bytes = sizeof words.program, .cwd_bytes = sizeof words.folder,
                       .args_bytes = sizeof words.base + sizeof words.end, .stream_mask = RUN_GUARD_STREAMS};
    unsigned char *tail;
    (void)head;
    if (event->verdict != RUN_PATCH_GOOD || row == NULL || row->base[0] == 0 || want.run_id == 0u) return;
    memcpy(words.base, row->base, sizeof words.base);
    tail = run_guard_emit_wanted(out, &want, sizeof words);
    if (tail == NULL) return;
    memcpy(tail, &words, sizeof words);
    ev_commit(out);
}

void run_guard_table_on_stored(run_guard_table *table, const ev_head *head, const proc_output_stored *event) {
    uint64_t run_id = steps_run(event->run_id);
    (void)head;
    if (!steps_is(event->run_id, STEPS_GUARD, STEPS_GUARD) || event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    for (uint32_t index = 0; index < RUN_GUARD_SLOTS; index++) {
        run_guard_slot *slot = &table->slots[index];
        if (run_id == 0u || slot->run_id != run_id) continue;
        slot->list_bytes = event->length;
        memcpy(slot->list, event->hash, sizeof slot->list);
    }
}

static bool read_whole(const proc_exited *event) {
    if (event->term_kind != PROC_TERM_EXITED || event->exit_code != 0) return false;
    return event->stdout_chunks == 1u && event->output_truncated == 0u;
}

void run_guard_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    const run_guard_slot *slot = run_guard_find(run_guard_read_table(view), steps_run(event->run_id));
    run_guard_check check;
    (void)head;
    if (!steps_is(event->run_id, STEPS_GUARD, STEPS_GUARD) || slot == NULL || !read_whole(event)) return;
    if (slot->list_bytes == 0u || slot->list_bytes > RUN_GUARD_LIST_MAX) return;
    check = (run_guard_check){.run_id = slot->run_id, .length = slot->list_bytes};
    memcpy(check.hash, slot->list, sizeof check.hash);
    run_guard_emit_check(out, &check);
}

static void send_guarded(ev_out *out, const run_guard_slot *slot, const patch_guard_ask *ask, patch_guard_room *room) {
    run_patch_guarded guarded = {.run_id = slot->run_id, .list_bytes = core_at_most_u32(ask->list_len, RUN_GUARD_LIST_MAX)};
    const patch_guard_sum *sum = &room->sum;
    unsigned char *tail;
    patch_guard(ask, room);
    guarded.files = sum->files;
    guarded.owner_files = sum->owner_files;
    guarded.unread_files = sum->unread_files;
    guarded.rows_bytes = sum->rows_bytes;
    tail = run_guard_emit_guarded(out, &guarded, sum->rows_bytes);
    if (tail == NULL) return;
    if (sum->rows_bytes > 0u) memcpy(tail, sum->rows, sum->rows_bytes);
    ev_commit(out);
}

void run_guard_on_check(const ev_view *view, const ev_head *head, const run_guard_check *event, ev_out *out) {
    const run_guard_slot *slot = run_guard_find(run_guard_read_table(view), event->run_id);
    uint32_t bytes = 0;
    uint32_t scratch_bytes = 0;
    patch_guard_room *room = ev_scratch(out, &scratch_bytes);
    const unsigned char *list;
    (void)head;
    if (slot == NULL || room == NULL || scratch_bytes < sizeof *room) return;
    list = ev_view_blob(view, event->hash, &bytes);
    if (list == NULL || bytes != event->length) return;
    send_guarded(out, slot, &(patch_guard_ask){.rows = slot->rows, .rows_len = slot->rows_bytes, .list = (const char *)list,
                                               .list_len = bytes, .file_count = slot->files}, room);
}
