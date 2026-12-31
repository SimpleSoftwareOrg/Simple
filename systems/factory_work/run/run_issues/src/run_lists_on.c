#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/project_rows/project_rows.h"
#include "systems/factory_work/run/run_issues/src/run_issues_glue.h"
#include "systems/factory_work/run/run_issues/src/run_lists_glue.h"
#include "systems/factory_work/run/steps/steps.h"

_Static_assert((int)RUN_LIST_CHECK_LENGTH_MAX == (int)PROC_CHUNK_BYTES_MAX, "the event takes every stored piece");
_Static_assert((int)RUN_LIST_CHECK_HASH_BYTES == (int)PROC_HASH_BYTES, "the event takes the hash of a stored piece");

static void send_empty(ev_out *out, const run_lists_slot *slot, uint8_t state, uint8_t reason) {
    run_project_issues empty = {.step_id = slot->book.step_id, .project = slot->project, .state = state, .reason = reason};
    if (run_issues_emit_project(out, &empty, 0) != NULL) ev_commit(out);
}

void run_lists_end(const ev_view *view, uint64_t step_id, uint8_t reason, ev_out *out) {
    const run_lists_slot *slot = run_lists_open(run_issues_read_lists(view), step_id);
    if (slot != NULL) send_empty(out, slot, RUN_LIST_FAILED, reason);
}

static void send_list(ev_out *out, const run_lists_slot *slot, const listing_list *list) {
    run_project_issues read = {.step_id = slot->book.step_id, .project = slot->project, .count = list->count,
                               .text_bytes = list->text_bytes, .state = RUN_LIST_READ};
    unsigned char *tail = run_issues_emit_project(out, &read, list->text_bytes);
    if (tail == NULL) return;
    memcpy(tail, list->text, list->text_bytes);
    ev_commit(out);
}

void run_issues_on_lists(const ev_view *view, const ev_head *head, const run_list_asked *event, ev_out *out) {
    char program[PROJECT_ROWS_NAME_BYTES];
    uint16_t folder = core_at_most_u16(strlen(run_issues_dir), UINT16_MAX);
    run_wanted want = {.run_id = steps_id(head->seq, STEPS_ISSUES), .wall_limit_ms = RUN_ISSUES_STEP_WALL_MS, .stream_mask = RUN_ISSUES_STREAMS};
    unsigned char *tail;
    if (run_lists_place(run_issues_read_lists(view), event->project) == NULL) return;
    if (!project_rows_name(project_rows_programs[PROJECT_ROWS_ISSUES], event->project, program, sizeof program)) return;
    want.program_bytes = core_at_most_u16(strlen(program), PROJECT_ROWS_NAME_BYTES);
    want.cwd_bytes = folder;
    tail = run_issues_emit_want(out, &want, want.program_bytes + folder);
    if (tail == NULL) return;
    memcpy(tail, program, want.program_bytes);
    memcpy(tail + want.program_bytes, run_issues_dir, folder);
    ev_commit(out);
}

static uint8_t why_not_whole(const run_lists_slot *slot, const proc_exited *event) {
    if (event->stdout_chunks != 1u || event->output_truncated != 0u) return RUN_WHY_OUTPUT;
    return slot->output_bytes == 0u ? RUN_WHY_STORE : 0u;
}

void run_lists_take_exited(const ev_view *view, const proc_exited *event, ev_out *out) {
    const run_lists_slot *slot = run_lists_open(run_issues_read_lists(view), event->run_id);
    run_list_check check = {.step_id = event->run_id};
    uint8_t why;
    if (slot == NULL) return;
    if (event->stdout_chunks == 0u && event->output_truncated == 0u) {
        send_empty(out, slot, RUN_LIST_READ, 0);
        return;
    }
    why = why_not_whole(slot, event);
    check.length = slot->output_bytes;
    memcpy(check.hash, slot->output, sizeof check.hash);
    if (why != 0u) send_empty(out, slot, RUN_LIST_FAILED, why);
    else run_issues_emit_check(out, &check);
}

void run_issues_on_check(const ev_view *view, const ev_head *head, const run_list_check *event, ev_out *out) {
    const run_lists_slot *slot = run_lists_step(run_issues_read_lists(view), event->step_id);
    uint32_t scratch_bytes = 0;
    uint32_t len = 0;
    run_issues_room *room = ev_scratch(out, &scratch_bytes);
    const unsigned char *bytes;
    (void)head;
    if (slot == NULL || room == NULL || scratch_bytes < sizeof *room) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || len != event->length) {
        send_empty(out, slot, RUN_LIST_FAILED, RUN_WHY_STORE);
        return;
    }
    listing_read(bytes, len, &room->list);
    if (room->list.count == 0u) send_empty(out, slot, RUN_LIST_FAILED, RUN_WHY_CONTENT);
    else send_list(out, slot, &room->list);
}
