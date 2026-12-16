#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

static const char cases_ask_broken_text[] = "Failed: the case files are not available; nothing was shown or changed.";
static const char cases_ask_args_text[] = "Refused: the arguments must be one JSON object of at most 65,472 bytes; nothing was changed.";
static const char cases_ask_outsider_text[] =
    "Refused: case files are for owners and the people they grant, signed in as a person; nothing was shown or changed.";

static const char cases_ask_unknown_text[] = "Refused: this tool is not in the version of the server that runs now; nothing was done.";

typedef struct cases_ask_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} cases_ask_work;

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

typedef void (*cases_ask_tool_fn)(const cases_ask_run *run);

static const cases_ask_tool_fn tools[CASES_TOOL_EXPORT] = {
    [CASES_TOOL_OPEN] = cases_ask_open_case,  [CASES_TOOL_GET] = cases_ask_get,
    [CASES_TOOL_LIST] = cases_ask_list,       [CASES_TOOL_GRANT] = cases_ask_grant,
    [CASES_TOOL_REVOKE] = cases_ask_revoke,   [CASES_TOOL_STATUS] = cases_ask_status,
    [CASES_TOOL_SET_PERSON] = cases_ask_set_person, [CASES_TOOL_PERSON] = cases_ask_person,
    [CASES_TOOL_PEOPLE] = cases_ask_people,   [CASES_TOOL_ROLE] = cases_ask_role,
    [CASES_TOOL_RELATE] = cases_ask_relate,   [CASES_TOOL_ENTRY] = cases_ask_entry,
    [CASES_TOOL_ENTRIES] = cases_ask_entries, [CASES_TOOL_ACTION] = cases_ask_action,
    [CASES_TOOL_DONE] = cases_ask_done,       [CASES_TOOL_OUTCOME] = cases_ask_set_outcome,
    [CASES_TOOL_BANS] = cases_ask_bans,       [CASES_TOOL_AUDIT] = cases_ask_audit,
    [CASES_TOOL_ERASE] = cases_ask_erase,
};

static void dispatch(uint16_t tool, const cases_ask_run *run) {
    if (tool < CASES_TOOL_EXPORT) tools[tool](run);
}

static bool open_run(const ev_view *view, const ev_head *head, ev_out *out, cases_ask_run *run) {
    uint32_t scratch_bytes = 0;
    run->head = head;
    run->out = out;
    run->today = cases_words_today(head->time_us);
    run->tonight = cases_words_tonight(head->time_us);
    run->scratch = ev_scratch(out, &scratch_bytes);
    run->facts = (cases_ask_facts){.roles = cases_ask_read_roles(view), .book = cases_ask_read_book(view),
                                   .text = cases_ask_read_text(view), .people = cases_ask_read_people(view),
                                   .entries = cases_ask_read_entries(view), .actions = cases_ask_read_actions(view),
                                   .audit = cases_ask_read_audit(view), .media = cases_ask_read_media(view)};
    if (run->scratch == NULL || scratch_bytes < sizeof *run->scratch) return false;
    if (run->facts.people == NULL || run->facts.entries == NULL || run->facts.actions == NULL) return false;
    if (run->facts.audit == NULL || run->facts.media == NULL) return false;
    return run->facts.roles != NULL && run->facts.book != NULL && run->facts.text != NULL;
}

static bool open_reader(cases_ask_work *work, const ev_view *view, cases_ask_run *run) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text);
    run->reader = &work->reader;
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

static void answer(const ev_view *view, cases_ask_run *run, cases_ask_work *work) {
    if (!open_run(view, run->head, run->out, run)) {
        cases_ask_say(run, cases_ask_broken_text, 1);
        return;
    }
    run->caller = house_roles_caller(run->facts.roles, &run->call->ticket);
    run->caller.door = run->caller.active;
    if (!cases_ask_admitted(&run->caller)) {
        cases_ask_outcome(run, CASES_SEEN_REFUSED);
        cases_ask_say(run, cases_ask_outsider_text, 1);
        return;
    }
    if (!open_reader(work, view, run)) {
        cases_ask_say(run, cases_ask_args_text, 1);
        return;
    }
    dispatch(run->call->ticket.tool, run);
}

void cases_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    cases_ask_work work;
    cases_viewed seen = {.conn = event->ticket.conn, .person = event->ticket.person, .caller = event->ticket.caller,
                         .action = cases_ask_action_of(event->ticket.tool), .outcome = CASES_SEEN_INVALID};
    cases_ask_run run = {.call = event, .head = head, .out = out, .seen = &seen};
    if (!envelope_holds(event) || event->ticket.tool == CASES_TOOL_EXPORT) return;
    if (event->ticket.tool >= CASES_TOOLS) {
        cases_ask_say(&run, cases_ask_unknown_text, 1);
        return;
    }
    answer(view, &run, &work);
    (void)cases_ask_emit_viewed(out, &seen);
}

void cases_ask_outcome(const cases_ask_run *run, uint8_t outcome) {
    run->seen->outcome = outcome;
}

void cases_ask_reply(const cases_ask_run *run, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, run->call->ticket.conn, &fixed);
    unsigned char *tail = cases_ask_emit_call_reply(run->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(reply, tail, bytes);
    ev_commit(run->out);
}

void cases_ask_say(const cases_ask_run *run, const char *text, uint8_t is_error) {
    core_str_t line = core_str_from_cstr(text);
    rows_reply reply = {.fill = cases_words_fill_line, .subject = &line, .is_error = is_error};
    cases_ask_reply(run, &reply);
}

bool cases_ask_refused(const cases_ask_run *run) {
    core_str_t text;
    rows_reply reply = {.fill = cases_words_fill_line, .subject = &text, .is_error = 1};
    if (!args_failing(run->reader)) return false;
    if (run->seen->outcome == CASES_SEEN_ALLOWED) cases_ask_outcome(run, CASES_SEEN_INVALID);
    text = core_buf_str(run->reader->text);
    cases_ask_reply(run, &reply);
    return true;
}

void cases_ask_known(const cases_ask_run *run, const char *const *names, uint8_t count) {
    args_keys keys = {.names = names, .count = count, .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ", .after = "."};
    (void)args_known(run->reader, &keys);
}

static void fill_note(rows *builder, const void *subject) {
    const cases_ask_note *note = subject;
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, note->head);
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, note->first);
    if (note->middle != NULL) {
        rows_literal(builder, note->middle);
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, note->second);
    }
    if (note->last != NULL) {
        rows_literal(builder, note->last);
        rows_unsigned(builder, CASES_ASK_KEY_NUMBER, note->third);
    }
    rows_literal(builder, note->tail);
    rows_literal(builder, "\n");
}

void cases_ask_noted(const cases_ask_run *run, const cases_ask_note *note) {
    rows_reply reply = {.fill = fill_note, .subject = note};
    cases_ask_reply(run, &reply);
}

void cases_ask_fail_number(args_reader *reader, const char *head, uint64_t number, const char *rest) {
    if (args_failing(reader)) return;
    args_fail(reader, head);
    core_buf_put_u64(reader->text, number);
    core_buf_put_str(reader->text, core_str_from_cstr(rest));
}
