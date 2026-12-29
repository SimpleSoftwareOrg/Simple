#ifndef SYSTEMS_FRONT_SHARED_FRONT_SCREENS_FRONT_ACTIONS_SCREENS_H
#define SYSTEMS_FRONT_SHARED_FRONT_SCREENS_FRONT_ACTIONS_SCREENS_H

    {.family = "screens", .name = "list", .tool = "list_screens",
     .summary = "List the pages and blocks with the number that stands, and the tries that wait (owners)."},
    {.family = "screens", .name = "show", .tool = "show_screen",
     .summary = "Show the JSON document of a page or block and its number, also of the ones in the program (owners)."},
    {.family = "screens", .name = "guide", .tool = "get_screens_guide",
     .summary = "How a page or block is written: its shape, every read with its facts, buttons and an example (owners)."},
    {.family = "screens", .name = "try", .tool = "try_screen",
     .summary = "Check a document and store it as a try that only the owners see; answers with the address or every fault (owners)."},
    {.family = "screens", .name = "keep", .tool = "keep_screen",
     .summary = "Put a try in place for everybody at once; without confirm only shows what would change (owners)."},
    {.family = "screens", .name = "undo", .tool = "undo_screen",
     .summary = "Go one step back at once, or to a number of the history, or to the one in the program (owners)."},
    {.family = "screens", .name = "history", .tool = "get_screen_history",
     .summary = "Show the last changes of a page or block: number, when, who and why (owners)."},
    {.family = "screens", .name = "drop", .tool = "drop_screen_try",
     .summary = "Throw away a try, or an earlier version that does not stand (owners)."},

#endif
