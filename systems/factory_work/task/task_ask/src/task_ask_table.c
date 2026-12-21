#include "systems/factory_work/task/task_ask/task_ask.h"

const declare_tool task_ask_rows[] = {
    {.name = "factory_status",
     .title = "Factory status",
     .description = "Answers that the factory holds no tasks yet (part one: fixed text).",
     .schema = "{\"type\":\"object\",\"properties\":{},\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table task_ask_table = {
    .tools = task_ask_rows,
    .tool_count = TASK_ASK_TOOLS,
};
