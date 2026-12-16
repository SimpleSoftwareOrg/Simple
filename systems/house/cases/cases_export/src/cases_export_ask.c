#include <stdbool.h>
#include <stdint.h>

#include "lib/view/args/args.h"
#include "systems/house/cases/cases_export/src/cases_export_glue.h"
#include "systems/house/cases/cases_export/src/cases_export_paper_parts.h"
#include "systems/house/cases/cases_words/cases_words.h"

enum { EXPORT_KEYS = 1 };

static const char *const export_keys[EXPORT_KEYS] = {"case"};
static const char broken_text[] = "Failed: the case files are not available; nothing was made.";
static const char args_text[] = "Refused: the arguments must be one JSON object of at most 65,472 bytes; nothing was made.";
static const char owners_text[] = "Refused: only owners can export a case, signed in as a person; nothing was made.";
static const char *const failed_words[] = {
    [EXPORT_OK] = "", [EXPORT_NO_CASE] = "the case was not there", [EXPORT_TOO_BIG] = "the text is over 1 MiB, the most an export can hold",
    [EXPORT_FULL] = "the room for exports is full", [EXPORT_NO_ROOM] = "the disk has too little room", [EXPORT_DISK] = "the file could not be written"};

typedef struct export_work {
    core_arena_t arena;
    core_buf_t text;
    args_reader reader;
} export_work;

typedef struct export_run {
    const call_request *call;
    const ev_head *head;
    ev_out *out;
    cases_export_facts facts;
    cases_export_scratch *scratch;
    house_caller caller;
    cases_viewed seen;
} export_run;

typedef struct export_note {
    const cases_keep_case *found;
    const cases_export_row *before;
    int64_t until_us;
} export_note;

static void reply_with(const export_run *run, const rows_reply *reply) {
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(reply, run->call->ticket.conn, &fixed);
    unsigned char *tail = cases_export_emit_call_reply(run->out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(reply, tail, bytes);
    ev_commit(run->out);
}

static void say(const export_run *run, core_str_t text) {
    rows_reply reply = {.fill = cases_words_fill_line, .subject = &text, .is_error = 1};
    reply_with(run, &reply);
}

static void fill_note(rows *builder, const void *subject) {
    const export_note *note = subject;
    rows_begin(builder, CASES_WORDS_SHAPE_LINE);
    rows_literal(builder, "The export of case ");
    cases_words_put_number(builder, note->found->number);
    rows_literal(builder, " is being made; it takes a few seconds. An owner downloads it on the /media page under Case export, with the case number ");
    rows_unsigned(builder, CASES_WORDS_KEY_NUMBER, note->found->case_id);
    rows_literal(builder, ". Available until ");
    cases_export_paper_put_time(builder, note->until_us);
    rows_literal(builder, "; a restart of the server removes it earlier. After that, make it again.\n"
                          "Before it is given to anybody, check the entries for real names: the file copies what people typed. "
                          "Contacts are left out and staff appear as a number.\n");
    if (note->before == NULL || note->before->phase != CASES_EXPORT_FAILED) return;
    rows_literal(builder, "The last try failed: ");
    rows_literal(builder, failed_words[note->before->outcome <= EXPORT_DISK ? note->before->outcome : EXPORT_DISK]);
    rows_literal(builder, ".\n");
}

static void start(export_run *run, const cases_keep_case *found) {
    const cases_export_book *exports = run->facts.exports;
    const cases_export_row *before = cases_export_of_case(exports, found->case_id);
    export_write event = {.starts = exports->starts, .stream = run->head->seq, .case_id = found->case_id, .editor = run->caller.person};
    export_note note = {.found = found, .before = before, .until_us = cases_export_until(run->head->time_us)};
    rows_reply reply = {.fill = fill_note, .subject = &note};
    if (before != NULL && before->phase == CASES_EXPORT_READY) (void)cases_export_let_go(run->out, exports->starts, before->hash);
    if (!cases_export_emit_write(run->out, &event)) return;
    run->seen.items = 1;
    reply_with(run, &reply);
}

static const cases_keep_case *pick(export_run *run, args_reader *reader, uint32_t case_id) {
    const cases_keep_case *found = cases_keep_find(run->facts.book, case_id);
    house_case_ask ask = {.action = HOUSE_CASE_EXPORT, .today = cases_words_today(run->head->time_us)};
    house_verdict verdict;
    if (args_failing(reader)) return NULL;
    run->seen.case_id = case_id;
    if (found != NULL) {
        cases_keep_facts(run->facts.book, case_id, &run->scratch->facts);
        ask.target = &run->scratch->facts;
    }
    verdict = house_access_case(&run->caller, &ask);
    run->seen.outcome = verdict.audit;
    if (verdict.answer == HOUSE_ALLOWED) return found;
    args_fail(reader, verdict.answer == HOUSE_NOT_FOUND ? "Not found: there is no such case that you may see." : owners_text);
    return NULL;
}

static void check_room(export_run *run, args_reader *reader, uint32_t case_id) {
    uint32_t room = CASES_EXPORT_ROOM;
    if (args_failing(reader)) return;
    room = cases_export_room(run->facts.exports, case_id, run->head->time_us);
    if (cases_export_waiting(cases_export_of_case(run->facts.exports, case_id), run->head->time_us)) {
        args_fail(reader, "This export is already being made; look on the /media page in a few seconds.");
    } else if (room == CASES_EXPORT_BUSY) {
        args_fail(reader, "Refused: 8 exports are being made, the most at once; try again in a minute; nothing was made.");
    } else if (room == CASES_EXPORT_NO_PLACE) {
        args_fail(reader, "Refused: 16 exports are kept, the most; they go at noon and at midnight, each within 24 hours; nothing was made.");
    }
    if (args_failing(reader)) run->seen.outcome = CASES_SEEN_INVALID;
}

static bool open_work(export_run *run, export_work *work, const ev_view *view) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes != run->call->args_bytes) return false;
    (void)core_arena_init(&work->arena, run->scratch->arena, sizeof run->scratch->arena);
    (void)core_buf_init(&work->text, run->scratch->text, sizeof run->scratch->text);
    return args_open(&work->reader, &work->arena, (core_str_t){.ptr = (const char *)tail, .len = tail_bytes}, &work->text);
}

static void answer(export_run *run, const ev_view *view) {
    static const args_keys keys = {.names = export_keys, .count = EXPORT_KEYS, .echo = ARGS_ECHO_MARK_CUT, .before = "unknown argument: ", .after = "."};
    export_work work;
    uint32_t case_id = 0;
    const cases_keep_case *found = NULL;
    if (!open_work(run, &work, view)) {
        say(run, core_str_from_cstr(args_text));
        return;
    }
    (void)args_known(&work.reader, &keys);
    (void)cases_words_id(&work.reader, "case", true, &case_id);
    found = pick(run, &work.reader, case_id);
    check_room(run, &work.reader, case_id);
    if (found == NULL || args_failing(&work.reader)) {
        say(run, core_buf_str(&work.text));
        return;
    }
    start(run, found);
}

static bool open_run(export_run *run, const ev_view *view) {
    uint32_t scratch_bytes = 0;
    run->scratch = ev_scratch(run->out, &scratch_bytes);
    run->facts = (cases_export_facts){.roles = cases_export_read_roles(view), .book = cases_export_read_book(view),
                                      .exports = cases_export_read_exports(view)};
    if (run->scratch == NULL || scratch_bytes < sizeof *run->scratch) return false;
    return run->facts.roles != NULL && run->facts.book != NULL && run->facts.exports != NULL;
}

static bool is_person(const house_caller *caller) {
    if (caller->caller_class != HOUSE_CALLER_PERSON || caller->person == 0u || !caller->active) return false;
    return caller->role == HOUSE_ROLE_STAFF || caller->role == HOUSE_ROLE_OWNER;
}

static void serve(export_run *run, const ev_view *view) {
    if (!open_run(run, view)) {
        say(run, core_str_from_cstr(broken_text));
        return;
    }
    run->caller = house_roles_caller(run->facts.roles, &run->call->ticket);
    run->caller.door = run->caller.active;
    if (is_person(&run->caller)) {
        answer(run, view);
        return;
    }
    run->seen.outcome = CASES_SEEN_REFUSED;
    say(run, core_str_from_cstr(owners_text));
}

void cases_export_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out) {
    export_run run = {.call = event, .head = head, .out = out,
                      .seen = {.conn = event->ticket.conn, .person = event->ticket.person, .caller = event->ticket.caller,
                               .action = HOUSE_CASE_EXPORT, .outcome = CASES_SEEN_INVALID}};
    if (event->ticket.tool != CASES_TOOL_EXPORT || event->ticket.reserved != 0u || event->args_bytes > CALL_ARGS_MAX) return;
    if (event->ticket.caller < CALL_CALLER_PERSON || event->ticket.caller > CALL_CALLER_LOGGED) return;
    serve(&run, view);
    (void)cases_export_emit_viewed(out, &run.seen);
}
