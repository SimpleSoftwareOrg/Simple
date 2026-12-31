#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/view/args/args.h"
#include "lib/view/projectarg/projectarg.h"
#include "lib/view/rows/rows.h"
#include "systems/factory_work/projects/projects_hold/src/projects_hold_glue.h"

enum { HOLD_SHAPE_TEXT = 1, HOLD_KEY_TEXT = 1 };

typedef struct hold_turn {
    const project_book *projects;
    const call_request *call;
    ev_out *out;
    project_held held;
    core_str_t note;
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} hold_turn;

static const char *const argument_names[] = {projectarg_name, "reason"};
static const args_keys argument_keys = {.names = argument_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                        .before = "unknown argument; the arguments are project and reason", .after = ""};
static const args_field note_field = {.name = "reason", .missing = NULL, .wrong = "reason must be a text", .bad = NULL, .low = 0, .high = 0};

static const char *const holder_words[PROJECT_HOLDERS + 1] = {"", "a person", "the release", "the loop", "a limit"};

static void put(core_buf_t *text, const char *words) {
    core_buf_put_str(text, core_str_from_cstr(words));
}

static void fill_text(rows *builder, const void *subject) {
    const core_str_t *said = subject;
    rows_begin(builder, HOLD_SHAPE_TEXT);
    rows_text(builder, HOLD_KEY_TEXT, *said);
}

static void reply(const hold_turn *turn, core_str_t said, uint8_t is_error) {
    rows_reply answer = {.fill = fill_text, .subject = &said, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&answer, turn->call->ticket.conn, &fixed);
    unsigned char *tail = projects_hold_emit_reply(turn->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&answer, tail, bytes);
    ev_commit(turn->out);
}

static bool open_arguments(hold_turn *turn, const ev_view *view, projects_hold_scratch *scratch) {
    core_str_t object = core_str_from_cstr("{}");
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    CORE_ARENA_START(&turn->arena, scratch->arena);
    CORE_BUF_START(&turn->text, scratch->text);
    if (tail_bytes != turn->call->args_bytes) return false;
    if (tail_bytes > 0u) object = (core_str_t){.ptr = (const char *)tail, .len = tail_bytes};
    return args_open(&turn->reader, &turn->arena, object, &turn->text);
}

static void check(hold_turn *turn, const project_row *row) {
    args_reader *reader = &turn->reader;
    if (args_failing(reader)) return;
    if (args_value(reader, projectarg_name) == NULL) args_fail(reader, "project is required: the name of a project or its number");
    else if (row == NULL) projectarg_unknown(reader, turn->projects);
    else if (turn->note.len > PROJECT_NOTE_MOST) args_fail(reader, "reason is too long: at most 200 bytes");
}

static const project_row *read_arguments(hold_turn *turn) {
    const project_row *row;
    args_known(&turn->reader, &argument_keys);
    row = projectarg_read(&turn->reader, turn->projects, &turn->held.project);
    turn->note = args_string_or(&turn->reader, &note_field, turn->note);
    check(turn, row);
    turn->held.note_bytes = core_at_most_u16(turn->note.len, PROJECT_NOTE_MOST);
    return args_failing(&turn->reader) ? NULL : row;
}

static bool emit(const hold_turn *turn) {
    unsigned char *tail = projects_hold_emit_held(turn->out, &turn->held, turn->held.note_bytes);
    if (tail == NULL) return false;
    if (turn->held.note_bytes > 0u) memcpy(tail, turn->note.ptr, turn->held.note_bytes);
    ev_commit(turn->out);
    return true;
}

static void say_who_else(core_buf_t *text, const project_row *row) {
    const char *before = "; it is still held by ";
    for (uint8_t holder = PROJECT_BY_PERSON + 1; holder <= PROJECT_HOLDERS; holder++) {
        if (project_hold_of(row, holder) == NULL) continue;
        put(text, before);
        put(text, holder_words[holder]);
        before = " and by ";
    }
}

static void say_done(core_buf_t *text, const project_row *row, uint8_t act) {
    size_t used;
    put(text, "project ");
    projectarg_put(text, row);
    if (act == PROJECT_HOLDS) {
        put(text, " is held: no new run starts there, runs at work go on");
        return;
    }
    put(text, " is no longer held by a person");
    used = core_buf_str(text).len;
    say_who_else(text, row);
    if (row->facts.state == PROJECT_CLOSED) put(text, "; it is closed in the list of projects");
    if (core_buf_str(text).len == used) put(text, ": runs can start there");
}

static void answer(hold_turn *turn) {
    const project_row *row = read_arguments(turn);
    if (row == NULL) {
        reply(turn, core_buf_str(&turn->text), 1);
    } else if (emit(turn)) {
        say_done(&turn->text, row, turn->held.act);
        reply(turn, core_buf_str(&turn->text), 0);
    }
}

static bool is_ours(const call_request *call) {
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->ticket.tool == PROJECTARG_TOOL_HOLD || call->ticket.tool == PROJECTARG_TOOL_OPEN;
}

void projects_hold_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    projects_hold_scratch *scratch = ev_scratch(out, &scratch_bytes);
    bool holds = event->ticket.tool == PROJECTARG_TOOL_HOLD;
    hold_turn turn = {.projects = projects_hold_read_book(view), .call = event, .out = out,
                      .held = {.question = head->seq, .person = event->ticket.person, .writer = PROJECT_WRITER_AGENT,
                               .act = holds ? PROJECT_HOLDS : PROJECT_LIFTS, .holder = PROJECT_BY_PERSON,
                               .runs = holds ? PROJECT_RUNS_GO_ON : PROJECT_RUNS_NOT_SAID}};
    if (!is_ours(event)) return;
    if (scratch == NULL || scratch_bytes < sizeof *scratch) reply(&turn, core_str_from_cstr("the factory has no room for this call"), 1);
    else if (!open_arguments(&turn, view, scratch)) reply(&turn, core_str_from_cstr("the arguments must be a JSON object"), 1);
    else answer(&turn);
}
