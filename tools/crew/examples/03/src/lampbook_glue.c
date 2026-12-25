#include <stddef.h>
#include <string.h>

#include "tools/crew/examples/03/src/lampbook_glue.h"

static void lampbook_lights_thunk_turned(void *state, const ev_head *head, const unsigned char *payload) {
    lamp_turned event;
    memcpy(&event, payload, sizeof event);
    lampbook_lights_on_turned(state, head, &event);
}

static const ev_fold lampbook_lights_folds[] = {
    {.kind = LAMP_TURNED, .least = sizeof(lamp_turned), .entry = &lamp_turned_entry, .fold = lampbook_lights_thunk_turned},
};

static const ev_selector lampbook_selectors[] = {
    {.name = "lamp.lights", .offset = offsetof(lampbook_state, lights), .bytes = sizeof(lamp_lights),
     .folds = lampbook_lights_folds, .fold_count = sizeof lampbook_lights_folds / sizeof lampbook_lights_folds[0]},
};

const ev_module lampbook_module = {
    .name = "lamp.book",
    .selectors = lampbook_selectors,
    .selector_count = sizeof lampbook_selectors / sizeof lampbook_selectors[0],
    .state_bytes = sizeof(lampbook_state),
};
