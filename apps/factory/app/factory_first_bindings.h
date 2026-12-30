#ifndef APPS_FACTORY_APP_FACTORY_FIRST_BINDINGS_H
#define APPS_FACTORY_APP_FACTORY_FIRST_BINDINGS_H

    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_SEND, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_RECEIVED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_IO_LINE, .driver = ROOT_DRIVER_CONSOLE},
    {.system = FACTORY_FRONT,
     .kind = FACTORY_MCP_OUTCALL_REQUEST,
     .reply = FACTORY_MCP_OUTCALL_ANSWERED,
     .driver = ROOT_DRIVER_HTTPS},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = TASK_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_HTTP_REFUSED, .driver = ROOT_DRIVER_SOCKET},
    {.system = FACTORY_FRONT, .kind = FACTORY_MCP_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = TASK_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_FRONT, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = EV_KIND_STEP_REFUSED, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = RUN_CLOCK_TICK, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = RUN_CLOCK_WAKE, .driver = ROOT_DRIVER_CLOCK},
    {.system = FACTORY_TASK, .kind = RUN_PROC_START_WANTED, .driver = FACTORY_PROCS_DRIVER},
    {.system = FACTORY_TASK, .kind = RUN_PROC_KILL_WANTED, .driver = FACTORY_PROCS_DRIVER},
    {.system = FACTORY_TASK, .kind = RUN_IO_BLOB_PART, .reply = RUN_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},
    {.system = FACTORY_TASK, .kind = RUN_IO_BLOB_CLOSE, .reply = RUN_IO_BLOB_STORED, .driver = ROOT_DRIVER_BLOBS},

#endif
