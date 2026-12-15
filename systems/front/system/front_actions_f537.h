#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_F537_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_ACTIONS_F537_H

    {.family = "cases", .name = "set_person", .summary = "Make or change an alias profile (owners).", .tool = "set_case_person"},
    {.family = "cases", .name = "person", .summary = "Read a profile you may see.", .tool = "get_case_person"},
    {.family = "cases", .name = "people", .summary = "The profiles you may see.", .tool = "list_case_people"},
    {.family = "cases", .name = "role", .summary = "Set a profile's role in a case (owners).", .tool = "set_case_role"},
    {.family = "cases", .name = "relate", .summary = "Link two cases or unlink them (owners).", .tool = "relate_cases"},
    {.family = "cases", .name = "entry", .summary = "Add a text entry to a case you may add to.", .tool = "add_case_entry"},
    {.family = "cases", .name = "entries", .summary = "Read a case's entries, oldest first.", .tool = "list_case_entries"},
    {.family = "cases", .name = "action", .summary = "Add or change an action of a case.", .tool = "set_case_action"},
    {.family = "cases", .name = "done", .summary = "Mark a case action done or open again.", .tool = "complete_case_action"},
    {.family = "cases", .name = "outcome", .summary = "Record an outcome or a door ban (owners).", .tool = "set_case_outcome"},
    {.family = "cases", .name = "bans", .summary = "The door bans active this club night.", .tool = "list_case_bans"},

#endif
