#ifndef SYSTEMS_DEMO_FRONT_SYSTEM_FRONT_ROWS_H
#define SYSTEMS_DEMO_FRONT_SYSTEM_FRONT_ROWS_H

enum { FRONT_STEP_BYTES = 2097152, FRONT_INBOX_BYTES = 131072, FRONT_INBOX_INPUTS = 4 };

static const endpoints_state front_endpoints_initial = {.own = {.system = FRONT_SYSTEM_NUMBER, .slot = FRONT_SUBSYSTEM_SLOT}};

static const declare_state front_declare_initial = {
    .table = {.families = demo_front_families, .actions = demo_front_actions,
              .server = FRONT_NEXT ? &demo_front_server_next : &demo_front_server, .endpoints = demo_front_endpoints, .family_count = DEMO_FRONT_FAMILIES,
              .action_count = DEMO_FRONT_ACTIONS, .endpoint_count = DEMO_FRONT_ENDPOINTS},
    .progress = {.own = {.system = FRONT_SYSTEM_NUMBER, .slot = FRONT_SUBSYSTEM_SLOT}}};

static const outcall_state front_outcall_initial = {.blobs = {.system = FRONT_SYSTEM_NUMBER}};

static const ev_bind front_serve_binds[] = {{MCPSERVE_ENVELOPE_SLOT_FIRST + 1, MCP_CALL_REQUEST_2}};

static const ev_instance front_instances[FRONT_INSTANCES] = {
    {.module = &http_module},
    {.module = &mcpserve_module, .state = FRONT_LINKED ? &demo_front_memory.serve : NULL,
     .state_bytes = sizeof(mcpserve_state),
     .binds = front_serve_binds, .bind_count = sizeof front_serve_binds / sizeof front_serve_binds[0]},
    {.module = &reply_module},
    {.module = &caller_module, .state = FRONT_LINKED ? &demo_front_memory.caller : NULL,
     .state_bytes = sizeof(caller_state)},
    {.module = &endpoints_module, .state = FRONT_LINKED ? &demo_front_memory.endpoints : NULL, .initial = &front_endpoints_initial,
     .state_bytes = sizeof(endpoints_state)},
    {.module = &declare_module, .state = FRONT_LINKED ? &demo_front_memory.declare : NULL, .initial = &front_declare_initial,
     .state_bytes = sizeof(declare_state)},
    {.module = &signin_module, .state = FRONT_LINKED ? &demo_front_memory.signin : NULL,
     .state_bytes = sizeof(signin_state)},
    {.module = &fetch_module, .state = FRONT_LINKED ? &demo_front_memory.fetch : NULL,
     .state_bytes = sizeof(fetch_state)},
    {.module = &outcall_module, .state = FRONT_LINKED ? &demo_front_memory.outcall : NULL, .initial = &front_outcall_initial,
     .state_bytes = sizeof(outcall_state)},
};

static const ev_subsystem front_subsystems[] = {
    {.name = "mcp", .catalog = &demo_mcp_catalog, .instances = front_instances, .instance_count = FRONT_INSTANCES},
};

static const ev_kind_ref front_inputs[] = {
    {MCP_HTTP_RECEIVED, &http_received_entry}, {MCP_HTTP_REFUSED, &http_refused_entry},
    {MCP_HTTP_CLOSED, &http_closed_entry},     {MCP_CLOCK_TICK, &clock_tick_entry},
    {MCP_OUTCALL_ANSWERED, &outcall_answered_entry},   {MCP_SIGNIN_ISSUER, &signin_issuer_entry},
    {MCP_IO_BLOB_STORED, &io_blob_stored_entry},       {MCP_SIGNIN_HOLD, &signin_hold_entry},
};

static const ev_kind_ref front_outlets[] = {
    {MCP_HTTP_SEND, &http_send_entry}, {MCP_HTTP_RECEIVED, &http_received_entry},
    {MCP_IO_LINE, &io_line_entry},     {MCP_OUTCALL_REQUEST, &outcall_request_entry},
    {MCP_HTTP_REFUSED, &http_refused_entry}, {MCP_CLOCK_WAKE, &clock_wake_entry},
};

#endif
