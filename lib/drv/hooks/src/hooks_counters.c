#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hooks/hooks.h"

static void hooks_bump(uint64_t *counter) {
    if (*counter != UINT64_MAX) *counter = *counter + 1;
}

static uint64_t *hooks_counters_field(hooks_counters_t *counters, hooks_result_t result) {
    switch (result) {
        case HOOKS_RESULT_BAD_REQUEST: return &counters->bad_request;
        case HOOKS_RESULT_NOT_FOUND: return &counters->not_found;
        case HOOKS_RESULT_TOO_LARGE: return &counters->too_large;
        case HOOKS_RESULT_FORBIDDEN: return &counters->forbidden;
        case HOOKS_RESULT_INTERNAL: return &counters->internal;
        case HOOKS_RESULT_ACCEPTED: return &counters->accepted;
        case HOOKS_RESULT_HANDSHAKE: return &counters->handshake;
        default: return NULL;
    }
}

void hooks_counters_note(hooks_counters_t *counters, hooks_result_t result) {
    if (counters == NULL) return;
    uint64_t *field = hooks_counters_field(counters, result);
    if (field != NULL) hooks_bump(field);
}
