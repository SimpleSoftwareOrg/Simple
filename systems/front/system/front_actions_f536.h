#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_F536_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_F536_H

    {.family = "cases", .name = "open", .summary = "Open a new case file (owners).", .tool = "open_case"},
    {.family = "cases", .name = "get", .summary = "Read a case you may see.", .tool = "get_case"},
    {.family = "cases", .name = "list", .summary = "The cases you may see, newest first.", .tool = "list_cases"},
    {.family = "cases", .name = "grant", .summary = "Let a person view or add to a case (owners).", .tool = "grant_case_access"},
    {.family = "cases", .name = "revoke", .summary = "End a person's access to a case (owners).", .tool = "revoke_case_access"},
    {.family = "cases", .name = "status", .summary = "How full the case files are; a warning from 80%.", .tool = "get_cases_status"},

#endif
