#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_agent/src/run_agent_glue.h"

static run_agent_pass *run_agent_pass_open(ev_out *out, const run_agent_slot *slot) {
    uint32_t room = 0;
    run_agent_pass *pass = ev_scratch(out, &room);
    if (pass == NULL || room < sizeof *pass) return NULL;
    memset(pass, 0, sizeof *pass);
    pass->run_id = slot->run_id;
    pass->tally = slot->tally;
    pass->scan = slot->scan;
    return pass;
}

static void run_agent_more(uint32_t *count, uint32_t more) {
    *count = more > UINT32_MAX - *count ? UINT32_MAX : *count + more;
}

static void run_agent_gap(run_agent_pass *pass, uint32_t lost) {
    run_agent_more(&pass->tally.missing, lost);
    agent_break(&pass->scan);
}

static bool run_agent_has_room(run_agent_pass *pass, uint32_t *sent, uint32_t most) {
    if (*sent < most) {
        (*sent)++;
        return true;
    }
    run_agent_more(&pass->tally.unlisted, 1u);
    return false;
}

static void run_agent_send_step(run_agent_pass *pass, const agent_line *line, ev_out *out) {
    run_agent_step event = {.run_id = pass->run_id, .step = pass->tally.steps, .chunk = line->chunk, .offset = line->offset};
    if (!run_agent_has_room(pass, &pass->steps_sent, RUN_AGENT_MOST_STEPS)) return;
    (void)run_agent_emit_step(out, &event);
}

static void run_agent_send_tool(run_agent_pass *pass, const agent_line *line, ev_out *out) {
    run_agent_tool event = {.run_id = pass->run_id, .step = pass->tally.steps, .chunk = line->chunk, .offset = line->offset,
                            .state = line->tool_state};
    if (!run_agent_has_room(pass, &pass->tools_sent, RUN_AGENT_MOST_TOOLS)) return;
    memcpy(event.name, line->tool, sizeof event.name);
    (void)run_agent_emit_tool(out, &event);
}

static void run_agent_send_usage(run_agent_pass *pass, const agent_line *line, ev_out *out) {
    run_agent_usage event = {.run_id = pass->run_id, .step = pass->tally.steps, .has_cost = line->has_cost,
                             .cost_micro = line->cost_micro};
    if (!run_agent_has_room(pass, &pass->usages_sent, RUN_AGENT_MOST_USAGES)) return;
    memcpy(event.tokens, line->tokens, sizeof event.tokens);
    (void)run_agent_emit_usage(out, &event);
}

static void run_agent_line_out(run_agent_pass *pass, const agent_line *line, ev_out *out) {
    run_agent_count(&pass->tally, line);
    if (line->kind == AGENT_LINE_STEP) run_agent_send_step(pass, line, out);
    if (line->kind == AGENT_LINE_TOOL) run_agent_send_tool(pass, line, out);
    if (line->kind == AGENT_LINE_USAGE) run_agent_send_usage(pass, line, out);
}

static void run_agent_feed_all(run_agent_pass *pass, agent_input input, ev_out *out) {
    agent_line line;
    while (input.len > 0u) {
        size_t used = agent_feed(&pass->scan, &input, &line);
        if (line.kind != AGENT_LINE_NONE) run_agent_line_out(pass, &line, out);
        input.bytes += used;
        input.len -= used;
        input.offset = (input.offset + used) & UINT32_MAX;
    }
}

static void run_agent_take(const ev_view *view, const proc_output_stored *event, run_agent_pass *pass, ev_out *out) {
    uint32_t bytes = 0;
    const unsigned char *data = ev_view_blob(view, event->hash, &bytes);
    agent_input input = {.bytes = data, .len = bytes, .chunk = event->index, .offset = 0u};
    if (data == NULL) {
        run_agent_gap(pass, 1u);
        return;
    }
    run_agent_feed_all(pass, input, out);
}

static void run_agent_send_read(run_agent_pass *pass, uint32_t index, ev_out *out) {
    run_agent_read event = {.run_id = pass->run_id, .index = index, .records = RUN_AGENT_SCAN_WORDS,
                            .layout = RUN_AGENT_SCAN_LAYOUT};
    unsigned char *rest;
    run_agent_more(&pass->tally.chunks, 1u);
    event.tally = pass->tally;
    rest = run_agent_emit_read(out, &event, sizeof pass->scan);
    if (rest == NULL) return;
    memcpy(rest, &pass->scan, sizeof pass->scan);
    ev_commit(out);
}

void run_agent_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_agent_table *agents = run_agent_read_table(view);
    uint32_t index = run_agent_reading(agents, event->run_id);
    const run_agent_slot *slot;
    run_agent_pass *pass;
    (void)head;
    if (index >= RUN_AGENT_SLOTS || event->stream != PROC_STREAM_STDOUT) return;
    slot = &agents->slots[index];
    if (event->index < slot->next_index) return;
    pass = run_agent_pass_open(out, slot);
    if (pass == NULL) return;
    if (event->index > slot->next_index) run_agent_gap(pass, event->index - slot->next_index);
    run_agent_take(view, event, pass, out);
    run_agent_send_read(pass, event->index, out);
}

static run_agent_ended run_agent_close(run_agent_pass *pass, const run_agent_slot *slot, const run_agent_end *end) {
    run_agent_ended event;
    agent_line line;
    if (end->chunks > slot->next_index) run_agent_gap(pass, end->chunks - slot->next_index);
    if (agent_finish(&pass->scan, &line)) run_agent_count(&pass->tally, &line);
    memset(&event, 0, sizeof event);
    event.run_id = slot->run_id;
    event.task_id = slot->task_id;
    event.exit_code = end->exit_code;
    event.signal = end->signal;
    event.tally = pass->tally;
    event.cause = run_agent_cause(end, &event.tally);
    event.outcome = run_agent_outcome(event.cause);
    return event;
}

static void run_agent_end_run(const ev_view *view, uint64_t run_id, const run_agent_end *end, ev_out *out) {
    const run_agent_table *agents = run_agent_read_table(view);
    uint32_t index = run_agent_reading(agents, run_id);
    run_agent_pass *pass;
    run_agent_ended event;
    if (index >= RUN_AGENT_SLOTS) return;
    pass = run_agent_pass_open(out, &agents->slots[index]);
    if (pass == NULL) return;
    event = run_agent_close(pass, &agents->slots[index], end);
    (void)run_agent_emit_ended(out, &event);
}

static uint8_t run_agent_signal_of(int32_t signal) {
    if (signal < 0 || signal > UINT8_MAX) return 0;
    return signal & UINT8_MAX;
}

void run_agent_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    run_agent_end end = {.exit_code = event->exit_code, .chunks = event->stdout_chunks, .kind = RUN_PROC_EXITED,
                         .term_kind = event->term_kind, .signal = run_agent_signal_of(event->signal)};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}

void run_agent_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    run_agent_end end = {.chunks = event->stdout_chunks, .kind = RUN_PROC_KILLED, .reason = event->reason,
                         .signal = run_agent_signal_of(event->signal)};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}

void run_agent_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    run_agent_end end = {.chunks = event->stdout_chunks, .kind = RUN_PROC_TIMED_OUT,
                         .signal = run_agent_signal_of(event->signal)};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}

void run_agent_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    run_agent_end end = {.kind = RUN_PROC_UNKNOWN};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}

void run_agent_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    run_agent_end end = {.kind = RUN_PROC_START_REFUSED};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}

void run_agent_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    run_agent_end end = {.kind = RUN_REFUSED};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}

void run_agent_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    run_agent_end end = {.kind = RUN_LOST};
    (void)head;
    run_agent_end_run(view, event->run_id, &end, out);
}
