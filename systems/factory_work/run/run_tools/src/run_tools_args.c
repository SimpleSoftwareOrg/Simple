#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/projectarg/projectarg.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/run_tools/src/run_tools_glue.h"

_Static_assert(BRIEF_NOTE_MAX == RUN_NOTE_MAX, "the brief takes every note the event takes");

static const char *const start_names[] = {"issue", "minutes", "steps", "project"};
static const char *const run_names[] = {"run"};
static const char *const listed_names[] = {projectarg_name};
static const char *const part_names[] = {"run", "part"};
static const char *const again_names[] = {"run", "note"};

static const args_keys start_keys = {.names = start_names, .count = 4, .echo = ARGS_ECHO_NONE,
                                     .before = "unknown argument; the arguments are issue, project, minutes and steps", .after = ""};
static const args_keys run_keys = {.names = run_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                   .before = "unknown argument; the only argument is run", .after = ""};
static const args_keys listed_keys = {.names = listed_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                      .before = "unknown argument; the only argument is project", .after = ""};
static const args_keys part_keys = {.names = part_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                    .before = "unknown argument; the arguments are run and part", .after = ""};
static const args_keys again_keys = {.names = again_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                     .before = "unknown argument; the arguments are run and note", .after = ""};
static const args_keys no_keys = {.names = run_names, .count = 0, .echo = ARGS_ECHO_NONE,
                                  .before = "unknown argument; this tool takes no arguments", .after = ""};

static const args_field issue_field = {.name = "issue", .missing = "issue is required",
                                       .wrong = "issue must be an integer from 1 to 99999999", .bad = NULL,
                                       .low = 1, .high = LISTING_NUMBER_MAX};
static const args_field minutes_field = {.name = "minutes", .missing = NULL,
                                         .wrong = "minutes must be an integer from 1 to 60", .bad = NULL,
                                         .low = 1, .high = RUN_TOOLS_MINUTES_MAX};
static const args_field steps_field = {.name = "steps", .missing = NULL,
                                       .wrong = "steps must be an integer from 1 to 500", .bad = NULL,
                                       .low = 1, .high = RUN_STEPS_MAX};
static const args_field run_field = {.name = "run", .missing = NULL,
                                     .wrong = "run must be a run number, a positive integer; leave it out for the newest run",
                                     .bad = NULL, .low = 1, .high = INT64_MAX};

static const args_field named_field = {.name = "run", .missing = "run is required: the number of the run, as in runs",
                                       .wrong = "run must be a run number, a positive integer", .bad = NULL, .low = 1, .high = INT64_MAX};
static const args_field part_field = {.name = "part", .missing = NULL, .wrong = "part must be an integer from 1 to 1000", .bad = NULL,
                                      .low = 1, .high = RUN_TOOLS_PARTS_MAX};

static const args_field note_field = {.name = "note", .missing = "note is required: say what is wrong with the patch",
                                      .wrong = "note must be a text", .bad = NULL, .low = 0, .high = 0};

static const uint8_t tool_verbs[RUN_TOOLS_COUNT] = {
    [RUN_TOOLS_START] = RUN_VERB_START, [RUN_TOOLS_STOP] = RUN_VERB_STOP, [RUN_TOOLS_PUBLISH] = RUN_VERB_PUBLISH,
    [RUN_TOOLS_DISCARD] = RUN_VERB_DISCARD, [RUN_TOOLS_RETRY] = RUN_VERB_RETRY};

bool run_tools_is_order(uint16_t tool) {
    return tool < RUN_TOOLS_COUNT && tool_verbs[tool] != 0u;
}

bool run_tools_read_start(args_reader *reader, const project_book *projects, run_project_asked *start) {
    uint64_t issue = 0;
    uint64_t minutes = 0;
    uint64_t steps = 0;
    (void)args_known(reader, &start_keys);
    (void)args_u64(reader, &issue_field, &issue);
    (void)projectarg_read(reader, projects, &start->project);
    (void)args_u64(reader, &minutes_field, &minutes);
    (void)args_u64(reader, &steps_field, &steps);
    start->issue = issue & UINT32_MAX;
    start->role = RUN_ROLE_BUILDING;
    start->wall_limit_ms = (minutes * RUN_MINUTE_MS) & UINT32_MAX;
    start->steps = steps & UINT16_MAX;
    start->source = RUN_SOURCE_TOOL;
    if (minutes > 0u) start->given |= RUN_GIVEN_WALL;
    if (steps > 0u) start->given |= RUN_GIVEN_STEPS;
    return !args_failing(reader);
}

bool run_tools_read_listed(args_reader *reader, const project_book *projects, uint32_t *project) {
    (void)args_known(reader, &listed_keys);
    (void)projectarg_read(reader, projects, project);
    return !args_failing(reader);
}

bool run_tools_read_part(args_reader *reader, run_show_read *asked) {
    uint64_t part = 1;
    (void)args_known(reader, &part_keys);
    (void)args_u64(reader, &named_field, &asked->run_id);
    (void)args_u64(reader, &part_field, &part);
    asked->part = (part - 1u) & UINT32_MAX;
    return !args_failing(reader);
}

static void check_note(args_reader *reader, core_str_t note) {
    if (args_failing(reader)) return;
    if (note.len > RUN_NOTE_MAX) {
        args_fail(reader, "note is ");
        run_tools_put_number(reader->text, "", note.len, " bytes, at most ");
        core_buf_put_u64(reader->text, RUN_NOTE_MAX);
    } else if (!brief_note_ok(note.ptr, note.len)) {
        args_fail(reader, "note says nothing: say what is wrong with the patch");
    }
}

bool run_tools_read_again(args_reader *reader, run_again_asked *asked, core_str_t *note) {
    (void)args_known(reader, &again_keys);
    (void)args_u64(reader, &named_field, &asked->run_id);
    (void)args_string(reader, &note_field, note);
    check_note(reader, *note);
    asked->note_bytes = note->len & UINT16_MAX;
    asked->source = RUN_SOURCE_TOOL;
    return !args_failing(reader);
}

bool run_tools_read_order(args_reader *reader, uint16_t tool, run_asked *order) {
    order->source = RUN_SOURCE_TOOL;
    order->verb = tool_verbs[tool];
    if (run_tools_is_order(tool) || tool == RUN_TOOLS_RUN || tool == RUN_TOOLS_LOG) {
        (void)args_known(reader, &run_keys);
        (void)args_u64(reader, tool == RUN_TOOLS_PUBLISH ? &named_field : &run_field, &order->run_id);
    } else {
        (void)args_known(reader, &no_keys);
    }
    return !args_failing(reader);
}
