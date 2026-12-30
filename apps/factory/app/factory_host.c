#include <stddef.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/app/factory_group.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/http/http.h"
#include "lib/mod/mcpserve/mcpserve.h"
#include "lib/mod/mcpserve/reply/reply.h"
#include "lib/mod/signin/fetch/signin_fetch.h"
#include "lib/mod/signin/signin.h"
#include "systems/factory_work/run/run_brief/run_brief.h"
#include "systems/factory_work/run/run_guard/run_guard.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/run_publish/run_publish.h"
#include "systems/factory_work/run/run_result/run_result.h"
#include "systems/factory_work/run/run_tools/run_tools.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/task/task_ask/task_ask.h"

enum {
    FACTORY_GROUP_BYTES = 8388608,
    FACTORY_WINDOW_BYTES = 73728,
    FACTORY_BLOCK_BYTES = 4096,
    FACTORY_WINDOWS = FACTORY_SYSTEMS + 1,
    FACTORY_INBOX_BYTES = 131072 + 131072,
    FACTORY_HOST_BYTES = FACTORY_GROUP_BYTES + RAWFILE_COMMIT_BYTES + FACTORY_WINDOWS * FACTORY_WINDOW_BYTES +
                         FACTORY_INBOX_BYTES,
    FACTORY_REPLAY_BYTES = 2 * (FACTORY_GROUP_BYTES + RAWFILE_COMMIT_BYTES) + FACTORY_WINDOWS * FACTORY_WINDOW_BYTES,
    FACTORY_MEMORY_BYTES = FACTORY_HOST_BYTES > FACTORY_REPLAY_BYTES ? FACTORY_HOST_BYTES : FACTORY_REPLAY_BYTES
};

enum {
    FACTORY_SCRATCH_BYTES = sizeof(mcpserve_scratch) > sizeof(reply_scratch) ? sizeof(mcpserve_scratch)
                                                                             : sizeof(reply_scratch),
    FACTORY_SCRATCH_BYTES_2 = sizeof(declare_scratch) > sizeof(signin_fetch_scratch) ? sizeof(declare_scratch)
                                                                                     : sizeof(signin_fetch_scratch),
    FACTORY_SCRATCH_BYTES_3 = sizeof(signin_scratch) > sizeof(http_route_scratch) ? sizeof(signin_scratch)
                                                                                  : sizeof(http_route_scratch),
    FACTORY_SCRATCH_BYTES_12 = FACTORY_SCRATCH_BYTES > FACTORY_SCRATCH_BYTES_2 ? FACTORY_SCRATCH_BYTES
                                                                               : FACTORY_SCRATCH_BYTES_2,
    FACTORY_SCRATCH_SIZE = FACTORY_SCRATCH_BYTES_12 > FACTORY_SCRATCH_BYTES_3 ? FACTORY_SCRATCH_BYTES_12
                                                                              : FACTORY_SCRATCH_BYTES_3
};

enum {
    FACTORY_SCRATCH_TASK = sizeof(task_ask_scratch),
    FACTORY_SCRATCH_SCREEN = sizeof(screen_press_scratch),
    FACTORY_SCRATCH_WORK = FACTORY_SCRATCH_TASK > FACTORY_SCRATCH_SCREEN ? FACTORY_SCRATCH_TASK : FACTORY_SCRATCH_SCREEN,
    FACTORY_SCRATCH_OUTPUT = RUN_OUTPUT_SCRATCH_BYTES,
    FACTORY_SCRATCH_RUN = FACTORY_SCRATCH_OUTPUT > RUN_BRIEF_SCRATCH_BYTES ? FACTORY_SCRATCH_OUTPUT : RUN_BRIEF_SCRATCH_BYTES,
    FACTORY_SCRATCH_RESULT = RUN_RESULT_SCRATCH_BYTES,
    FACTORY_SCRATCH_END = FACTORY_SCRATCH_RESULT > RUN_PUBLISH_SCRATCH_BYTES ? FACTORY_SCRATCH_RESULT : RUN_PUBLISH_SCRATCH_BYTES,
    FACTORY_SCRATCH_PATCH = RUN_GUARD_SCRATCH_BYTES,
    FACTORY_SCRATCH_LAST = FACTORY_SCRATCH_END > FACTORY_SCRATCH_PATCH ? FACTORY_SCRATCH_END : FACTORY_SCRATCH_PATCH,
    FACTORY_SCRATCH_RUNS = FACTORY_SCRATCH_RUN > FACTORY_SCRATCH_LAST ? FACTORY_SCRATCH_RUN : FACTORY_SCRATCH_LAST,
    FACTORY_SCRATCH_ALL = FACTORY_SCRATCH_WORK > FACTORY_SCRATCH_RUNS ? FACTORY_SCRATCH_WORK : FACTORY_SCRATCH_RUNS,
    FACTORY_SCRATCH_ROOM = FACTORY_SCRATCH_SIZE > FACTORY_SCRATCH_ALL ? FACTORY_SCRATCH_SIZE : FACTORY_SCRATCH_ALL
};

_Static_assert(FACTORY_SCRATCH_ROOM >= sizeof(run_tools_scratch), "the run tools fit the scratch");

static _Alignas(8) unsigned char factory_memory[FACTORY_MEMORY_BYTES];
static _Alignas(16) unsigned char factory_room[FACTORY_SCRATCH_ROOM];
static _Alignas(8) evplan_kind factory_kinds[FACTORY_PLAN_KINDS];
static _Alignas(8) evplan_ref factory_refs[FACTORY_PLAN_REFS];
static _Alignas(8) evplan_instance factory_instances[FACTORY_PLAN_INSTANCES];

const evhost_config factory_host = {
    .application = &factory_application,
    .tables = {.kinds = factory_kinds,
               .kind_cap = FACTORY_PLAN_KINDS,
               .refs = factory_refs,
               .ref_cap = FACTORY_PLAN_REFS,
               .instances = factory_instances,
               .instance_cap = FACTORY_PLAN_INSTANCES},
    .memory = {.bytes = factory_memory, .size = sizeof factory_memory},
    .scratch = factory_room,
    .scratch_bytes = sizeof factory_room,
    .group_bytes = FACTORY_GROUP_BYTES,
    .window_bytes = FACTORY_WINDOW_BYTES,
    .block_bytes = FACTORY_BLOCK_BYTES,
    .group_steps = FACTORY_GROUP_STEPS,
};
