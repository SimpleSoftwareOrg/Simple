#include "systems/factory_work/task/task_ask/task_ask.h"

const declare_tool task_ask_rows[] = {
    {.name = "factory_status",
     .title = "Factory status",
     .description = "Lists the factory's tasks, one line each: task number, issue and title.",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
    {.name = "factory_add",
     .title = "Add a factory task",
     .description = "Adds a task for an issue of the first project. It is refused when the issue already has a task or the factory "
                    "holds 64 tasks.",
     .schema = "{\"type\":\"object\",\"properties\":{"
               "\"issue\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":99999999,"
               "\"description\":\"The number of the issue.\"},"
               "\"title\":{\"type\":\"string\",\"description\":\"The task title, 1 to 200 bytes.\"}},"
               "\"required\":[\"issue\",\"title\"],\"additionalProperties\":false}",
     .annotations = 0},
};

const declare_table task_ask_table = {
    .tools = task_ask_rows,
    .tool_count = TASK_ASK_TOOLS,
};
