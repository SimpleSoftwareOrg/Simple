#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/view/rows/rows.h"
#include "systems/factory_work/run/disk_words/disk_words.h"
#include "systems/factory_work/run/run_tools/src/run_tools_glue.h"

enum { TOOLS_SHAPE_TEXT = 1, TOOLS_KEY_TEXT = 1 };

typedef struct tools_turn {
    const ev_view *view;
    const ev_head *head;
    const call_request *call;
    ev_out *out;
    run_asked order;
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} tools_turn;

static void fill_text(rows *builder, const void *subject) {
    const core_str_t *said = subject;
    rows_begin(builder, TOOLS_SHAPE_TEXT);
    rows_text(builder, TOOLS_KEY_TEXT, *said);
}

void run_tools_reply(ev_out *out, uint64_t conn, core_str_t said, uint8_t is_error) {
    rows_reply reply = {.fill = fill_text, .subject = &said, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = run_tools_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

static void refuse(const tools_turn *turn, const char *words) {
    run_tools_reply(turn->out, turn->call->ticket.conn, core_str_from_cstr(words), 1);
}

static bool open_arguments(tools_turn *turn, run_tools_scratch *scratch) {
    core_str_t object = core_str_from_cstr("{}");
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(turn->view, &tail_bytes);
    CORE_ARENA_START(&turn->arena, scratch->arena);
    CORE_BUF_START(&turn->text, scratch->text);
    if (tail_bytes != turn->call->args_bytes) return false;
    if (tail_bytes > 0u) object = (core_str_t){.ptr = (const char *)tail, .len = tail_bytes};
    return args_open(&turn->reader, &turn->arena, object, &turn->text);
}

static bool has_place(const tools_turn *turn) {
    if (run_tools_wait_of(run_tools_read_waits(turn->view), 0) != NULL) return true;
    refuse(turn, "busy, ask again");
    return false;
}

static const char *which_of_them(const tools_turn *turn) {
    static const char *const names[RUN_RUNS_MAX + 1] = {NULL, NULL, "two runs are working: name the run",
                                                        "three runs are working: name the run", "four runs are working: name the run"};
    uint32_t working = run_ledger_working(run_tools_read_ledger(turn->view));
    if (turn->order.run_id != 0u || turn->order.verb == RUN_VERB_START || turn->order.verb == RUN_VERB_ISSUES) return NULL;
    return names[working < RUN_RUNS_MAX ? working : RUN_RUNS_MAX];
}

static void send_order(tools_turn *turn) {
    const char *which = which_of_them(turn);
    if (which != NULL) {
        refuse(turn, which);
    } else if (has_place(turn)) {
        run_tools_emit_asked(turn->out, &turn->order);
    }
}

static void emit_start(ev_out *out, const run_project_asked *named) {
    run_start_asked plain = {.call_seq = named->call_seq, .issue = named->issue, .wall_limit_ms = named->wall_limit_ms,
                             .steps = named->steps, .given = named->given, .source = named->source};
    if (named->project == RUN_PROJECT_FIRST) run_tools_emit_start(out, &plain);
    else run_tools_emit_project(out, named);
}

static void send_start(tools_turn *turn) {
    run_project_asked start = {.call_seq = turn->head->seq};
    if (!run_tools_read_start(&turn->reader, run_tools_read_projects(turn->view), &start)) refuse(turn, core_buf_cstr(&turn->text));
    else if (has_place(turn)) emit_start(turn->out, &start);
}

static void ask_for_issues(const tools_turn *turn, uint32_t project) {
    const run_issues_book *book = run_lists_of(run_tools_read_lists(turn->view), project);
    run_list_asked asked = {.project = project};
    if (book != NULL && (book->asking != 0u || !run_tools_issues_stale(book, turn->head->time_us))) return;
    run_tools_emit_list_asked(turn->out, &asked);
}

static void refresh_issues(tools_turn *turn) {
    const run_issues_book *book = run_tools_read_issues(turn->view);
    if (book == NULL || book->asking != 0u || !run_tools_issues_stale(book, turn->head->time_us)) return;
    turn->order.source = RUN_SOURCE_TOOL;
    turn->order.verb = RUN_VERB_ISSUES;
    run_tools_emit_asked(turn->out, &turn->order);
}

static const run_ledger_row *row_of(const tools_turn *turn, uint64_t run_id) {
    const run_ledger_book *book = run_tools_read_ledger(turn->view);
    return run_id == 0u ? run_ledger_newest(book) : run_ledger_find(book, run_id);
}

static void refuse_text(tools_turn *turn, const run_ledger_row *row, const char *words) {
    if (row == NULL) {
        refuse(turn, "no such run");
        return;
    }
    run_tools_put_number(&turn->text, "run ", row->run_id, words);
    run_tools_put(&turn->text, run_tools_state_word(row));
    refuse(turn, core_buf_cstr(&turn->text));
}

static void answer_patch(tools_turn *turn, const run_ledger_row *row, uint32_t part) {
    run_show_read asked = {.part = part, .conn = turn->call->ticket.conn, .source = RUN_SOURCE_TOOL, .what = RUN_SHOW_PATCH};
    if (!run_ledger_has_patch(row)) {
        refuse_text(turn, row, " has no stored patch: ");
        return;
    }
    asked.run_id = row->run_id;
    asked.bytes = row->patch_bytes;
    memcpy(asked.hash, row->patch, sizeof asked.hash);
    run_tools_emit_show(turn->out, &asked);
}

static void answer_said(tools_turn *turn, const run_ledger_row *row, uint32_t part) {
    run_said_read asked = {.part = part, .conn = turn->call->ticket.conn, .source = RUN_SOURCE_TOOL};
    if (!run_ledger_has_words(row)) {
        refuse_text(turn, row, " has no stored words of its agent: ");
        return;
    }
    asked.run_id = row->run_id;
    asked.bytes = row->said.bytes;
    asked.status = row->said.status;
    asked.claims = run_ledger_claims(row);
    memcpy(asked.hash, row->said.hash, sizeof asked.hash);
    memcpy(asked.report, row->report, sizeof asked.report);
    run_tools_emit_said(turn->out, &asked);
}

static void answer_part(tools_turn *turn) {
    run_show_read asked = {0};
    const run_ledger_row *row;
    if (!run_tools_read_part(&turn->reader, &asked)) {
        refuse(turn, core_buf_cstr(&turn->text));
        return;
    }
    row = run_ledger_find(run_tools_read_ledger(turn->view), asked.run_id);
    if (turn->call->ticket.tool == RUN_TOOLS_PATCH) answer_patch(turn, row, asked.part);
    else answer_said(turn, row, asked.part);
}

static void emit_again(const tools_turn *turn, const run_again_asked *asked, const char *note) {
    unsigned char *tail = run_tools_emit_again(turn->out, asked, asked->note_bytes);
    if (tail == NULL) return;
    memcpy(tail, note, asked->note_bytes);
    ev_commit(turn->out);
}

static void send_again(tools_turn *turn) {
    run_again_asked asked = {.call_seq = turn->head->seq};
    core_str_t note = {.ptr = NULL, .len = 0};
    const run_ledger_row *row;
    if (!run_tools_read_again(&turn->reader, &asked, &note)) {
        refuse(turn, core_buf_cstr(&turn->text));
        return;
    }
    row = run_ledger_find(run_tools_read_ledger(turn->view), asked.run_id);
    if (!run_ledger_has_patch(row)) {
        refuse_text(turn, row, " has no stored patch: ");
        return;
    }
    if (!has_place(turn)) return;
    memcpy(asked.patch, row->patch, sizeof asked.patch);
    emit_again(turn, &asked, note.ptr);
}

static const run_issues_book *issues_of(const tools_turn *turn, uint32_t project) {
    if (project == RUN_PROJECT_FIRST) return run_tools_read_issues(turn->view);
    return run_lists_of(run_tools_read_lists(turn->view), project);
}

static void answer_issues(tools_turn *turn) {
    const project_book *projects = run_tools_read_projects(turn->view);
    uint32_t project = RUN_PROJECT_FIRST;
    if (!run_tools_read_listed(&turn->reader, projects, &project)) {
        refuse(turn, core_buf_cstr(&turn->text));
        return;
    }
    run_tools_put_project(&turn->text, "project ", projects, project);
    if (project != RUN_PROJECT_FIRST) run_tools_put(&turn->text, ": ");
    run_tools_say_issues(&turn->text, issues_of(turn, project), turn->head->time_us);
    run_tools_reply(turn->out, turn->call->ticket.conn, core_buf_str(&turn->text), 0);
    if (project == RUN_PROJECT_FIRST) refresh_issues(turn);
    else ask_for_issues(turn, project);
}

static bool reads_its_own(uint16_t tool) {
    return tool == RUN_TOOLS_ISSUES || tool == RUN_TOOLS_START || tool == RUN_TOOLS_AGAIN || tool == RUN_TOOLS_PATCH || tool == RUN_TOOLS_SAID;
}

static void answer_own(tools_turn *turn) {
    if (turn->call->ticket.tool == RUN_TOOLS_ISSUES) answer_issues(turn);
    else if (turn->call->ticket.tool == RUN_TOOLS_START) send_start(turn);
    else if (turn->call->ticket.tool == RUN_TOOLS_AGAIN) send_again(turn);
    else answer_part(turn);
}

static uint8_t say_run(tools_turn *turn) {
    run_tools_row_view shown = {.row = row_of(turn, turn->order.run_id), .patch = run_tools_read_patch(turn->view),
                                .book = run_tools_read_ledger(turn->view), .projects = run_tools_read_projects(turn->view),
                                .screen = run_tools_read_screen(turn->view),
                                .now_us = turn->head->time_us};
    run_tools_say_run(&turn->text, &shown);
    return shown.row == NULL ? 1 : 0;
}

static uint8_t say_log(tools_turn *turn) {
    const run_view *screen = run_tools_read_screen(turn->view);
    uint64_t held = screen == NULL ? 0u : screen->run_id;
    uint64_t asked = turn->order.run_id;
    if (asked == 0u || asked == held) {
        run_tools_say_log(&turn->text, screen, run_tools_read_ledger(turn->view));
        return 0;
    }
    if (row_of(turn, asked) == NULL) {
        run_tools_put(&turn->text, "no such run");
        return 1;
    }
    run_tools_put_number(&turn->text, "only the log of the newest run is kept: run ", held, "");
    return 1;
}

static void say_disk(tools_turn *turn) {
    const run_disk_state *disk = run_tools_read_disk(turn->view);
    disk_words_view view = run_disk_view(disk, turn->head->time_us);
    if (disk == NULL) {
        run_tools_put(&turn->text, "The disk is not watched by this factory");
        return;
    }
    disk_words_say(&turn->text, &view);
}

static void say_runs(tools_turn *turn) {
    run_tools_row_view shown = {.book = run_tools_read_ledger(turn->view), .projects = run_tools_read_projects(turn->view),
                                .now_us = turn->head->time_us};
    run_tools_say_runs(&turn->text, &shown);
}

static void answer_reading(tools_turn *turn) {
    uint16_t tool = turn->call->ticket.tool;
    uint8_t is_error = 0;
    if (tool == RUN_TOOLS_RUNS) say_runs(turn);
    if (tool == RUN_TOOLS_LOG) is_error = say_log(turn);
    if (tool == RUN_TOOLS_RUN) is_error = say_run(turn);
    if (tool == RUN_TOOLS_DISK) say_disk(turn);
    run_tools_reply(turn->out, turn->call->ticket.conn, core_buf_str(&turn->text), is_error);
}

static bool is_ours(const call_request *call) {
    if (call->ticket.tool == RUN_TOOLS_HOLD || call->ticket.tool == RUN_TOOLS_OPEN) return false;
    return call->ticket.caller >= CALL_CALLER_PERSON && call->ticket.caller <= CALL_CALLER_LOGGED;
}

void run_tools_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    run_tools_scratch *scratch = ev_scratch(out, &scratch_bytes);
    tools_turn turn = {.view = view, .head = head, .call = event, .out = out, .order = {.call_seq = head->seq}};
    uint16_t tool = event->ticket.tool;
    if (!is_ours(event)) return;
    if (tool >= RUN_TOOLS_COUNT) refuse(&turn, "no such tool");
    else if (scratch == NULL || scratch_bytes < sizeof *scratch) refuse(&turn, "the factory has no room for this call");
    else if (!open_arguments(&turn, scratch)) refuse(&turn, "the arguments must be a JSON object");
    else if (reads_its_own(tool)) answer_own(&turn);
    else if (!run_tools_read_order(&turn.reader, tool, &turn.order)) refuse(&turn, core_buf_cstr(&turn.text));
    else if (run_tools_is_order(tool)) send_order(&turn);
    else answer_reading(&turn);
}

void run_tools_on_answered(const ev_view *view, const ev_head *head, const run_answered *event, ev_out *out) {
    const run_tools_wait *wait = run_tools_wait_of(run_tools_read_waits(view), event->call_seq);
    uint32_t scratch_bytes = 0;
    run_tools_scratch *scratch = ev_scratch(out, &scratch_bytes);
    run_tools_row_view known = {.book = run_tools_read_ledger(view), .projects = run_tools_read_projects(view), .now_us = head->time_us};
    core_buf_t text;
    uint32_t project = 0;
    if (event->source != RUN_SOURCE_TOOL || event->call_seq == 0u || wait == NULL) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch) return;
    if (event->answer == RUN_ANSWER_TAKEN && !core_narrow_u32(wait->project, &project)) return;
    CORE_BUF_START(&text, scratch->text);
    run_tools_say_answer(&text, event, &known);
    if (event->answer == RUN_ANSWER_TAKEN) run_tools_put_project(&text, " of project ", known.projects, project);
    run_tools_reply(out, wait->conn, core_buf_str(&text), event->answer == RUN_ANSWER_TAKEN ? 0 : 1);
}
