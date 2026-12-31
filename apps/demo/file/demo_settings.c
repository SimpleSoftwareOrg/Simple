#include "apps/demo/file/demo_settings.h"

#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "lib/mod/signin/catalog/signin_catalog.h"
#include "systems/demo_front/mcp/catalog/mcp_catalog.h"

enum { FIRST_SLOTS = 1, NEXT_SLOTS = 2 };

static uint8_t hold(root_setting_job *job, uint8_t slots) {
    const signin_hold wanted = {.slots = slots};
    const signin_pace *pace = job->state;
    if (job->capacity < sizeof wanted) return ROOT_SETTING_REFUSED;
    memcpy(job->payload, &wanted, sizeof wanted);
    job->length = sizeof wanted;
    return pace != NULL && pace->hold_slots == slots ? ROOT_SETTING_SAME : ROOT_SETTING_POST;
}

static uint8_t hold_first(root_setting_job *job) {
    return hold(job, FIRST_SLOTS);
}

static uint8_t hold_next(root_setting_job *job) {
    return hold(job, NEXT_SLOTS);
}

const root_setting demo_first_settings[DEMO_SETTINGS] = {
    {.make = hold_first, .selector = "signin.pace", .state_bytes = sizeof(signin_pace), .system = DEMO_SERVED_FRONT, .kind = MCP_SIGNIN_HOLD},
};

const root_setting demo_next_settings[DEMO_SETTINGS] = {
    {.make = hold_next, .selector = "signin.pace", .state_bytes = sizeof(signin_pace), .system = DEMO_SERVED_FRONT, .kind = MCP_SIGNIN_HOLD},
};
