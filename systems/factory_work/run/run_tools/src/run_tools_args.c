#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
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
    uint64_t issue;
    uint64_t minutes;
    uint64_t steps;
    args_known(reader, &start_keys);
    issue = args_u64_or(reader, &issue_field, 0);
    start->project = projectarg_number(reader, projects);
    minutes = args_u64_or(reader, &minutes_field, 0);
    steps = args_u64_or(reader, &steps_field, 0);
    start->issue = core_at_most_u32(issue, LISTING_NUMBER_MAX);
    start->role = RUN_ROLE_BUILDING;
    start->wall_limit_ms = core_at_most_u32(minutes * RUN_MINUTE_MS, RUN_TOOLS_MINUTES_MAX * RUN_MINUTE_MS);
    start->steps = core_at_most_u16(steps, RUN_STEPS_MAX);
    start->source = RUN_SOURCE_TOOL;
    if (minutes > 0u) start->given |= RUN_GIVEN_WALL;
    if (steps > 0u) start->given |= RUN_GIVEN_STEPS;
    return !args_failing(reader);
}

bool run_tools_read_listed(args_reader *reader, const project_book *projects, uint32_t *project) {
    args_known(reader, &listed_keys);
    *project = projectarg_number(reader, projects);
    return !args_failing(reader);
}

bool run_tools_read_part(args_reader *reader, run_show_read *asked) {
    uint64_t part;
    args_known(reader, &part_keys);
    asked->run_id = args_u64_or(reader, &named_field, asked->run_id);
    part = args_u64_or(reader, &part_field, 1);
    asked->part = core_at_most_u32(part - 1u, RUN_TOOLS_PARTS_MAX - 1u);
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
    args_known(reader, &again_keys);
    asked->run_id = args_u64_or(reader, &named_field, asked->run_id);
    *note = args_string_or(reader, &note_field, *note);
    check_note(reader, *note);
    asked->note_bytes = core_at_most_u16(note->len, RUN_NOTE_MAX);
    asked->source = RUN_SOURCE_TOOL;
    return !args_failing(reader);
}

bool run_tools_read_order(args_reader *reader, uint16_t tool, run_asked *order) {
    order->source = RUN_SOURCE_TOOL;
    order->verb = tool_verbs[tool];
    if (run_tools_is_order(tool) || tool == RUN_TOOLS_RUN || tool == RUN_TOOLS_LOG) {
        args_known(reader, &run_keys);
        order->run_id = args_u64_or(reader, tool == RUN_TOOLS_PUBLISH ? &named_field : &run_field, order->run_id);
    } else {
        args_known(reader, &no_keys);
    }
    return !args_failing(reader);
}
