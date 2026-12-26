#ifndef APPS_FACTORY_APP_FACTORY_FRONT_ROUTES_H
#define APPS_FACTORY_APP_FACTORY_FRONT_ROUTES_H

    {.from = FACTORY_FRONT,
     .from_kind = FACTORY_MCP_CALL_REQUEST_1,
     .into = FACTORY_TASK,
     .into_kind = FACTORY_FOREIGN_CALL_REQUEST_1,
     .entry = &call_request_1_entry},
    {.from = FACTORY_FRONT,
     .from_kind = FACTORY_MCP_ENDPOINTS_VERDICT,
     .into = FACTORY_TASK,
     .into_kind = FACTORY_FOREIGN_ENDPOINTS_VERDICT,
     .entry = &endpoints_verdict_entry},
    {.from = FACTORY_FRONT,
     .from_kind = FACTORY_MCP_CALLER_ASK,
     .into = FACTORY_TASK,
     .into_kind = TASK_CALLER_ASK,
     .entry = &caller_ask_entry},

#endif
