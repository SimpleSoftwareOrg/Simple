#include <string.h>

#include "systems/posting/channels/chan_sends/src/chan_sends_internal.h"

static void chan_sends_starts_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    channels_started event;
    memcpy(&event, payload, sizeof event);
    chan_sends_starts_on_started(state, head, &event);
}

static const ev_fold chan_sends_starts_folds[] = {
    {.kind = CHANNELS_STARTED, .least = sizeof(channels_started), .entry = &channels_started_entry,
     .fold = chan_sends_starts_thunk_started},
};

static const ev_selector chan_sends_selectors[] = {
    {.name = "channels.sends", .offset = 0, .bytes = sizeof(chan_sends_state), .folds = chan_sends_starts_folds,
     .fold_count = sizeof chan_sends_starts_folds / sizeof chan_sends_starts_folds[0]},
};

const ev_module chan_sends_module = {
    .name = "channels.chan_sends",
    .selectors = chan_sends_selectors,
    .selector_count = sizeof chan_sends_selectors / sizeof chan_sends_selectors[0],
    .state_bytes = sizeof(chan_sends_state),
};
