#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"

clockwake_need run_keep_need_view(const ev_view *view, int64_t time_us) {
    (void)time_us;
    return run_keep_need(run_keep_read_table(view));
}

const clockwake_probe run_keep_clock_probe = {
    .selector = "run.table", .wake_offset = offsetof(run_table, wake_s), .need = run_keep_need_view};

static run_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    run_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

run_after *run_keep_begin(const ev_view *view, const ev_head *head, ev_out *out) {
    run_after *after = scratch_of(out);
    const run_table *table = run_keep_read_table(view);
    if (after == NULL || table == NULL) return NULL;
    memcpy(&after->table, table, sizeof after->table);
    after->head = *head;
    after->begun = true;
    return after;
}

run_after *run_keep_after_of(ev_out *out) {
    run_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

bool run_keep_send_start(ev_out *out, const proc_start_wanted *start, const run_keep_tail *tail) {
    run_after *after = run_keep_after_of(out);
    uint32_t folder = tail->marked ? tail->folder_bytes : 0u;
    unsigned char *rest;
    if (after == NULL) return false;
    rest = run_keep_emit_start(out, start, tail->name_bytes + folder + tail->rest_bytes);
    if (rest == NULL) return false;
    memcpy(rest, tail->name, tail->name_bytes);
    memcpy(rest + tail->name_bytes, tail->folder, folder);
    if (tail->rest_bytes > 0u) memcpy(rest + tail->name_bytes + folder, tail->rest, tail->rest_bytes);
    ev_commit(out);
    run_keep_table_on_start(&after->table, &after->head, start);
    return true;
}

bool run_keep_send_refused(ev_out *out, const run_refused *event) {
    run_after *after = run_keep_after_of(out);
    if (after == NULL || !run_keep_emit_refused(out, event)) return false;
    run_keep_table_on_refused(&after->table, &after->head, event);
    return true;
}

bool run_keep_send_lost(ev_out *out, const run_lost *event) {
    run_after *after = run_keep_after_of(out);
    if (after == NULL || !run_keep_emit_lost(out, event)) return false;
    run_keep_table_on_lost(&after->table, &after->head, event);
    return true;
}

bool run_keep_send_kill(ev_out *out, const proc_kill_wanted *event) {
    run_after *after = run_keep_after_of(out);
    if (after == NULL || !run_keep_emit_kill(out, event)) return false;
    run_keep_table_on_kill(&after->table, &after->head, event);
    return true;
}
