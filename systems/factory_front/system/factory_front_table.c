#include "systems/factory_front/system/factory_front_table.h"

#include "lib/fmt/httproute/httproute.h"

const declare_server factory_front_server = {
    .name = "factory",
    .version = "0.1.0",
    .instructions = "Factory server. Call the factory family with action issues to list open issues, start with an "
                    "issue number to run an agent on it, runs and run to follow it, log for its last lines, stop to "
                    "end it, patch with a run number to read what it changed, part by part, publish with a run number to open "
                    "a public pull request, retry to run again, action again with a run number and a note to have its patch "
                    "repaired, discard to delete its files and disk to see what uses the disk. "
                    "Name the project with start when it is not the first; hold and open stop and allow new runs of a project. "
                    "Actions status and add list and add tasks.",
    .has_directory = 1,
};

const declare_family factory_front_families[FACTORY_FRONT_FAMILIES] = {
    {.name = "factory",
     .title = "Factory",
     .summary = "Run agents on issues, publish their patches, and keep the task list.",
     .order = 0},
};

const declare_action factory_front_actions[FACTORY_FRONT_ACTIONS] = {
    {.family = "factory",
     .name = "status",
     .summary = "Lists the factory's tasks: task number, issue and title.",
     .tool = "factory_status"},
    {.family = "factory",
     .name = "add",
     .summary = "Adds a task for an issue (issue number and title).",
     .tool = "factory_add"},
    {.family = "factory",
     .name = "issues",
     .summary = "Lists the newest 40 open issues with the factory's label.",
     .tool = "factory_issues"},
    {.family = "factory",
     .name = "start",
     .summary = "Starts an agent run on an issue (issue number, optional project, minutes and steps). It takes minutes, up to an hour.",
     .tool = "factory_start"},
    {.family = "factory",
     .name = "stop",
     .summary = "Stops the run at work.",
     .tool = "factory_stop"},
    {.family = "factory",
     .name = "runs",
     .summary = "Lists the runs, newest first.",
     .tool = "factory_runs"},
    {.family = "factory",
     .name = "run",
     .summary = "Shows one run: state, usage, changed files and what is possible now. While it works, ask about every 30 s.",
     .tool = "factory_run"},
    {.family = "factory",
     .name = "log",
     .summary = "Shows the last log lines of the newest run.",
     .tool = "factory_log"},
    {.family = "factory",
     .name = "publish",
     .summary = "Opens a public pull request from a run's patch, under the GitHub login of the factory (run number). Read all parts of the patch first.",
     .tool = "factory_publish"},
    {.family = "factory",
     .name = "discard",
     .summary = "Deletes a run's directories.",
     .tool = "factory_discard"},
    {.family = "factory",
     .name = "retry",
     .summary = "Starts a new run on the same issue.",
     .tool = "factory_retry"},
    {.family = "factory",
     .name = "patch",
     .summary = "Shows a run's patch before it is published (run number, optional part).",
     .tool = "factory_patch"},
    {.family = "factory",
     .name = "said",
     .summary = "Shows what a run's agent says: its claimed checks, last message and commands (run number, optional part).",
     .tool = "factory_said"},
    {.family = "factory",
     .name = "disk",
     .summary = "Shows what uses the disk: free space, largest and fastest growing folders, what is garbage and why.",
     .tool = "factory_disk"},
    {.family = "factory",
     .name = "again",
     .summary = "Repairs a ready run's patch: a new run gets the patch and your note (run number, note).",
     .tool = "factory_again"},
    {.family = "factory",
     .name = "hold",
     .summary = "Holds a project: no new run starts there until it is opened (project, optional note).",
     .tool = "factory_hold"},
    {.family = "factory",
     .name = "open",
     .summary = "Opens a project that was held (project, optional note).",
     .tool = "factory_open"},
};

const declare_endpoint factory_front_endpoints[FACTORY_FRONT_ENDPOINTS] = {
    {.path = "/mcp", .verbs = 1 << (HTTPROUTE_POST - 1), .serve = 1, .order = 0},
};

const declare_table factory_front_table = {
    .families = factory_front_families,
    .actions = factory_front_actions,
    .server = &factory_front_server,
    .endpoints = factory_front_endpoints,
    .family_count = FACTORY_FRONT_FAMILIES,
    .action_count = FACTORY_FRONT_ACTIONS,
    .endpoint_count = FACTORY_FRONT_ENDPOINTS,
};
