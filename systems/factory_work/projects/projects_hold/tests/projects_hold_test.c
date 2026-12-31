#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/projectarg/projectarg.h"
#include "lib/view/rows/rows.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/projects/projects_hold/src/projects_hold_glue.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { ROOM = 32768, OUTS = 2, SEQ = 77, PERSON = 5, CONN = 9, SECOND = 2, LONG_NOTE = 201, ARGS = 512 };

typedef struct sent_event {
    uint32_t len;
    uint16_t kind;
    bool whole;
    uint8_t reserved;
    _Alignas(8) unsigned char bytes[ROOM];
} sent_event;

typedef struct wrong_case {
    const char *arguments;
    const char *said;
} wrong_case;

static const wrong_case wrong_cases[] = {
    {"{}", "project is required: the name of a project or its number"},
    {"{\"project\":7}", "there is no such project; the projects are: Clock (1), Kettle (2)"},
    {"{\"project\":\"Cup\"}", "there is no such project; the projects are: Clock (1), Kettle (2)"},
    {"{\"project\":2,\"run\":1}", "unknown argument; the arguments are project and reason"},
    {"{\"project\":2,\"reason\":1}", "reason must be a text"},
    {"[]", "the arguments must be a JSON object"},
};

static sent_event sent[OUTS];
static uint32_t count;
static project_book book;
static _Alignas(16) projects_hold_scratch room;
static char said[ROOM];

static unsigned char *keep(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (count == OUTS || len > ROOM) return NULL;
    sent[count] = (sent_event){.len = len, .kind = kind};
    return sent[count].bytes;
}

static void done(ev_out *out) {
    (void)out;
    sent[count].whole = true;
    count++;
}

static void *scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof room;
    return &room;
}

static void add(uint32_t number, const char *name) {
    project_row *row = &book.rows[book.count];
    row->facts = (project_set){.project = number, .name_bytes = strlen(name) & UINT16_MAX, .state = PROJECT_OPEN};
    memcpy(row->name, name, row->facts.name_bytes);
    book.count++;
}

static void two_projects(void) {
    memset(&book, 0, sizeof book);
    add(1, "Clock");
    add(SECOND, "Kettle");
}

static const ev_out_ops keep_out_ops = {.reserve = keep, .commit = done, .scratch = scratch_of};

static void call_as(uint8_t caller, uint16_t tool, const char *arguments) {
    ev_view_read read = {.state = &book, .bytes = sizeof book};
    uint32_t bytes = strlen(arguments) & UINT32_MAX;
    ev_view view = {.reads = &read, .read_count = 1, .tail = (const unsigned char *)arguments, .tail_bytes = bytes};
    ev_head head = {.seq = SEQ};
    ev_out out = {.ops = &keep_out_ops};
    call_request event = {.ticket = {.conn = CONN, .person = PERSON, .tool = tool, .caller = caller}, .args_bytes = bytes};
    count = 0;
    projects_hold_on_call_asked(&view, &head, &event, &out);
}

static const char *answer_at(uint32_t place, uint8_t is_error) {
    call_reply fixed;
    core_buf_t text;
    if (count != place + 1u || sent[place].kind != RUN_CALL_REPLY || !sent[place].whole) return "no answer";
    memcpy(&fixed, sent[place].bytes, sizeof fixed);
    if (fixed.conn != CONN || fixed.is_error != is_error) return "another answer";
    (void)core_buf_init(&text, said, sizeof said);
    if (rows_render(sent[place].bytes + sizeof fixed, sent[place].len - CALL_REPLY_BYTES, &text) != ROWS_RENDERED) return "no text";
    return core_buf_cstr(&text);
}

static bool wrote(const project_held *want, const char *note) {
    uint32_t bytes = strlen(note) & UINT32_MAX;
    if (count == 0u || sent[0].kind != PROJECTS_HELD || sent[0].len != sizeof *want + bytes) return false;
    return memcmp(sent[0].bytes, want, sizeof *want) == 0 && memcmp(sent[0].bytes + sizeof *want, note, bytes) == 0;
}

static void t_hold_writes_the_event_and_says_it(ctest_t *test) {
    project_held want = {.question = SEQ, .project = SECOND, .person = PERSON, .note_bytes = 5, .act = PROJECT_HOLDS,
                         .holder = PROJECT_BY_PERSON, .runs = PROJECT_RUNS_GO_ON, .writer = PROJECT_WRITER_AGENT};
    two_projects();
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_HOLD, "{\"project\":\"Kettle\",\"reason\":\"noise\"}");
    CHECK(test, wrote(&want, "noise"));
    CHECK_EQ_STR(test, answer_at(1, 0), "project Kettle (2) is held: no new run starts there, runs at work go on");
    CHECK_EQ_U64(test, project_may_hold(&book, &want), PROJECT_TAKEN);
}

static void t_open_takes_only_the_hold_of_the_person_back(ctest_t *test) {
    project_held want = {.question = SEQ, .project = SECOND, .person = PERSON, .act = PROJECT_LIFTS,
                         .holder = PROJECT_BY_PERSON, .writer = PROJECT_WRITER_AGENT};
    two_projects();
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_OPEN, "{\"project\":2}");
    CHECK(test, wrote(&want, ""));
    CHECK_EQ_STR(test, answer_at(1, 0), "project Kettle (2) is no longer held by a person: runs can start there");
    book.rows[1].holds[PROJECT_BY_RELEASE - 1].held = 1;
    book.rows[1].holds[PROJECT_BY_LIMIT - 1].held = 1;
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_OPEN, "{\"project\":2}");
    CHECK_EQ_STR(test, answer_at(1, 0), "project Kettle (2) is no longer held by a person; it is still held by the release and by a limit");
    two_projects();
    book.rows[1].facts.state = PROJECT_CLOSED;
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_OPEN, "{\"project\":2}");
    CHECK_EQ_STR(test, answer_at(1, 0), "project Kettle (2) is no longer held by a person; it is closed in the list of projects");
}

static void t_each_other_holder_is_named(ctest_t *test) {
    static const char *const names[] = {"the release", "the loop", "a limit"};
    core_buf_t text;
    static char want[ARGS];
    for (uint8_t holder = PROJECT_BY_RELEASE; holder <= PROJECT_HOLDERS; holder++) {
        two_projects();
        book.rows[1].holds[holder - 1u].held = 1;
        call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_OPEN, "{\"project\":2}");
        (void)core_buf_init(&text, want, sizeof want);
        core_buf_put_str(&text, core_str_from_cstr("project Kettle (2) is no longer held by a person; it is still held by "));
        core_buf_put_str(&text, core_str_from_cstr(names[holder - PROJECT_BY_RELEASE]));
        CHECK_EQ_STR(test, answer_at(1, 0), core_buf_cstr(&text));
    }
}

static void t_each_caller_of_a_tool_is_written_as_an_agent(ctest_t *test) {
    project_held want = {.question = SEQ, .project = SECOND, .person = PERSON, .act = PROJECT_HOLDS,
                         .holder = PROJECT_BY_PERSON, .runs = PROJECT_RUNS_GO_ON, .writer = PROJECT_WRITER_AGENT};
    two_projects();
    for (uint8_t caller = 0; caller <= CALL_CALLER_MAX + 1; caller++) {
        bool known = caller >= CALL_CALLER_PERSON && caller <= CALL_CALLER_LOGGED;
        call_as(caller, PROJECTARG_TOOL_HOLD, "{\"project\":2}");
        CHECK_EQ_U64(test, count, known ? 2u : 0u);
        CHECK(test, wrote(&want, "") == known);
    }
}

static void t_a_closed_project_is_opened_by_its_number(ctest_t *test) {
    two_projects();
    book.rows[1].facts.state = PROJECT_CLOSED;
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_OPEN, "{\"project\":\"Kettle\"}");
    CHECK_EQ_STR(test, answer_at(0, 1), "the project Kettle (2) is closed; only its number names it now");
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_OPEN, "{\"project\":2}");
    CHECK_EQ_STR(test, answer_at(1, 0), "project Kettle (2) is no longer held by a person; it is closed in the list of projects");
}

static void t_an_empty_book_holds_nothing_and_says_so(ctest_t *test) {
    memset(&book, 0, sizeof book);
    call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_HOLD, "{\"project\":1}");
    CHECK_EQ_STR(test, answer_at(0, 1), "there is no such project");
}

static void t_a_wrong_argument_writes_nothing(ctest_t *test) {
    two_projects();
    for (size_t index = 0; index < sizeof wrong_cases / sizeof wrong_cases[0]; index++) {
        call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_HOLD, wrong_cases[index].arguments);
        CHECK_EQ_STR(test, answer_at(0, 1), wrong_cases[index].said);
    }
}

static void t_a_note_has_a_limit(ctest_t *test) {
    static char note[LONG_NOTE + 1];
    static char arguments[ARGS];
    core_buf_t text;
    two_projects();
    memset(note, 'n', LONG_NOTE);
    for (uint32_t cut = 0; cut <= 1u; cut++) {
        note[LONG_NOTE - cut] = 0;
        (void)core_buf_init(&text, arguments, sizeof arguments);
        core_buf_put_str(&text, core_str_from_cstr("{\"project\":1,\"reason\":\""));
        core_buf_put_str(&text, core_str_from_cstr(note));
        core_buf_put_str(&text, core_str_from_cstr("\"}"));
        call_as(CALL_CALLER_PERSON, PROJECTARG_TOOL_HOLD, core_buf_cstr(&text));
        if (cut == 0u) CHECK_EQ_STR(test, answer_at(0, 1), "reason is too long: at most 200 bytes");
        else CHECK_EQ_STR(test, answer_at(1, 0), "project Clock (1) is held: no new run starts there, runs at work go on");
    }
}

static void t_other_tools_and_callers_are_left_alone(ctest_t *test) {
    two_projects();
    for (uint16_t tool = 0; tool <= 2u * PROJECTARG_TOOL_OPEN; tool++) {
        if (tool == PROJECTARG_TOOL_HOLD || tool == PROJECTARG_TOOL_OPEN) continue;
        call_as(CALL_CALLER_PERSON, tool, "{\"project\":2}");
        CHECK_EQ_U64(test, count, 0);
    }
    call_as(CALL_CALLER_DESK, PROJECTARG_TOOL_HOLD, "{\"project\":2}");
    CHECK_EQ_U64(test, count, 0);
}

CTEST_SUITE("projects_hold",
            {"hold_writes_the_event_and_says_it", t_hold_writes_the_event_and_says_it},
            {"open_takes_only_the_hold_of_the_person_back", t_open_takes_only_the_hold_of_the_person_back},
            {"each_other_holder_is_named", t_each_other_holder_is_named},
            {"each_caller_of_a_tool_is_written_as_an_agent", t_each_caller_of_a_tool_is_written_as_an_agent},
            {"a_closed_project_is_opened_by_its_number", t_a_closed_project_is_opened_by_its_number},
            {"an_empty_book_holds_nothing_and_says_so", t_an_empty_book_holds_nothing_and_says_so},
            {"a_wrong_argument_writes_nothing", t_a_wrong_argument_writes_nothing},
            {"a_note_has_a_limit", t_a_note_has_a_limit},
            {"other_tools_and_callers_are_left_alone", t_other_tools_and_callers_are_left_alone})
