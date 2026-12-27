#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_issues/src/run_issues_glue.h"
#include "systems/factory_work/run/run_issues/src/run_lists_glue.h"
#include "systems/factory_work/run/steps/steps.h"

const char run_issues_program[] = "gh-issues";
const char run_issues_dir[] = "gh";

static void fail_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    run_issues_failed failed = {.reason = why};
    if (run_issues_mine(run_issues_read_book(view), step_id)) (void)run_issues_emit_failed(out, &failed);
    else run_lists_end(view, step_id, why, out);
}

static void send_list(ev_out *out, const listing_list *list) {
    run_issues_listed listed = {.count = list->count, .text_bytes = list->text_bytes};
    unsigned char *tail = run_issues_emit_listed(out, &listed, list->text_bytes);
    if (tail == NULL) return;
    memcpy(tail, list->text, list->text_bytes);
    ev_commit(out);
}

void run_issues_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const run_issues_book *book = run_issues_read_book(view);
    run_issues_wanted ask = {.ask_seq = head->seq};
    (void)event;
    if (book == NULL || book->count > 0u || book->asking != 0u) return;
    (void)run_issues_emit_ask(out, &ask);
}

void run_issues_on_wanted(const ev_view *view, const ev_head *head, const run_issues_wanted *event, ev_out *out) {
    const run_issues_book *book = run_issues_read_book(view);
    uint32_t program = strlen(run_issues_program) & UINT16_MAX;
    uint32_t cwd = strlen(run_issues_dir) & UINT16_MAX;
    run_wanted want = {.run_id = steps_id(head->seq, STEPS_ISSUES), .wall_limit_ms = RUN_ISSUES_STEP_WALL_MS,
                       .program_bytes = program & UINT16_MAX, .cwd_bytes = cwd & UINT16_MAX,
                       .stream_mask = RUN_ISSUES_STREAMS};
    unsigned char *tail;
    (void)event;
    if (book == NULL || book->asking != 0u) return;
    tail = run_issues_emit_want(out, &want, program + cwd);
    if (tail == NULL) return;
    memcpy(tail, run_issues_program, program);
    memcpy(tail + program, run_issues_dir, cwd);
    ev_commit(out);
}

void run_issues_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t len = 0;
    run_issues_room *room = ev_scratch(out, &scratch_bytes);
    const unsigned char *bytes;
    (void)head;
    if (!run_issues_mine(run_issues_read_book(view), event->run_id)) return;
    if (event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || room == NULL || scratch_bytes < sizeof *room) return;
    listing_read(bytes, len, &room->list);
    send_list(out, &room->list);
}

void run_issues_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    run_issues_listed none = {.count = 0};
    (void)head;
    if (event->term_kind != PROC_TERM_EXITED || event->exit_code != 0) {
        fail_step(view, event->run_id, RUN_WHY_EXIT, out);
        return;
    }
    if (!run_issues_mine(run_issues_read_book(view), event->run_id)) run_lists_take_exited(view, event, out);
    else if (event->stdout_chunks != 0u) return;
    else if (run_issues_emit_listed(out, &none, 0) != NULL) ev_commit(out);
}

void run_issues_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_issues_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_issues_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_issues_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_REFUSED, out);
}

void run_issues_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_REFUSED, out);
}

void run_issues_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}
