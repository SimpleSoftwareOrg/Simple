#include <stddef.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/handback/handback.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/screen/catalog/screen_catalog.h"
#include "systems/factory_work/task/catalog/task_catalog.h"

enum { PLAN_CONN = 1, PLAN_INPUTS = 7, PLAN_AGAIN = 2, PLAN_START_BYTES = 158, PLAN_ADD_BYTES = 149 };

typedef struct plan_start {
    ui_action action;
    char line[PLAN_START_BYTES + 1];
} plan_start;

typedef struct plan_add {
    ui_action action;
    char line[PLAN_ADD_BYTES + 1];
} plan_add;

static const clock_tick plan_tick = {.at_s = 1, .asked_s = 1};
static const ui_opened plan_opened = {.conn = PLAN_CONN};
static const ui_closed plan_closed = {.conn = PLAN_CONN, .reason = UI_CLOSED_PEER_GONE};
static const run_limit plan_limit = {.runs = RUN_RUNS_DEFAULT};
static const plan_start plan_starts = {.action = {.conn = PLAN_CONN, .bytes = PLAN_START_BYTES},
                                  .line = "{\"version\":\"1.0\",\"action\":{\"name\":\"start\",\"surfaceId\":\"run\","
                                          "\"sourceComponentId\":\"run_start\",\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{\"issue\":\"576\"}}}"};
static const plan_add plan_adds = {.action = {.conn = PLAN_CONN, .bytes = PLAN_ADD_BYTES},
                                  .line = "{\"version\":\"1.0\",\"action\":{\"name\":\"add\",\"surfaceId\":\"skeleton\","
                                          "\"sourceComponentId\":\"add_button\",\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{}}}"};

static const evhost_input plan_inputs[PLAN_INPUTS] = {
    {.system = FACTORY_TASK, .kind = RUN_LIMIT, .len = sizeof plan_limit, .payload = &plan_limit},
    {.system = FACTORY_TASK, .kind = SCREEN_UI_OPENED, .len = sizeof plan_opened, .payload = &plan_opened},
    {.system = FACTORY_TASK, .kind = SCREEN_UI_ACTION, .len = offsetof(plan_start, line) + PLAN_START_BYTES, .payload = &plan_starts},
    {.system = FACTORY_TASK, .kind = SCREEN_UI_ACTION, .len = offsetof(plan_add, line) + PLAN_ADD_BYTES, .payload = &plan_adds},
    {.system = FACTORY_TASK, .kind = SCREEN_UI_CLOSED, .len = sizeof plan_closed, .payload = &plan_closed},
    {.system = FACTORY_TASK, .kind = RUN_CLOCK_TICK, .len = sizeof plan_tick, .payload = &plan_tick},
    {.system = FACTORY_TASK, .kind = TASK_CLOCK_TICK, .len = sizeof plan_tick, .payload = &plan_tick},
};

const handback_plan handback_today = {
    .host = &factory_host, .inputs = plan_inputs, .input_count = PLAN_INPUTS, .again_count = PLAN_AGAIN};
