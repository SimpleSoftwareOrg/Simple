#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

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

void run_guard_table_on_ready(run_guard_table *table, const ev_head *head, const run_patch_ready *event, ev_bytes rows) {
    run_guard_slot *slot = &table->slots[table->next % RUN_GUARD_SLOTS];
    (void)head;
    if (event->verdict != RUN_PATCH_GOOD || rows.len != event->rows_bytes || rows.len > sizeof slot->rows) return;
    memset(slot, 0, sizeof *slot);
    slot->run_id = event->run_id;
    slot->rows_bytes = rows.len;
    slot->files = event->files;
    if (rows.len > 0u) memcpy(slot->rows, rows.bytes, rows.len);
    table->next++;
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

static bool is_list(const proc_output_stored *event) {
    if (!steps_is(event->run_id, STEPS_GUARD, STEPS_GUARD) || event->stream != PROC_STREAM_STDOUT) return false;
    return event->index == 0u && event->length <= RUN_GUARD_LIST_MAX;
}

static void send_guarded(ev_out *out, const run_guard_slot *slot, const patch_guard_ask *ask, patch_guard_sum *sum) {
    run_patch_guarded guarded = {.run_id = slot->run_id, .list_bytes = ask->list_len & UINT32_MAX};
    unsigned char *tail;
    patch_guard(ask, sum);
    guarded.files = sum->files;
    guarded.owner_files = sum->owner_files;
    guarded.unread_files = sum->unread_files;
    guarded.rows_bytes = sum->rows_bytes;
    tail = run_guard_emit_guarded(out, &guarded, sum->rows_bytes);
    if (tail == NULL) return;
    if (sum->rows_bytes > 0u) memcpy(tail, sum->rows, sum->rows_bytes);
    ev_commit(out);
}

void run_guard_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_guard_slot *slot = run_guard_find(run_guard_read_table(view), steps_run(event->run_id));
    uint32_t bytes = 0;
    uint32_t room = 0;
    patch_guard_sum *sum = ev_scratch(out, &room);
    const unsigned char *list;
    (void)head;
    if (!is_list(event) || slot == NULL || sum == NULL || room < sizeof *sum) return;
    list = ev_view_blob(view, event->hash, &bytes);
    if (list == NULL || bytes != event->length || bytes == 0u || list[bytes - 1u] != '\n') return;
    send_guarded(out, slot, &(patch_guard_ask){.rows = slot->rows, .rows_len = slot->rows_bytes, .list = (const char *)list,
                                               .list_len = bytes, .file_count = slot->files}, sum);
}
