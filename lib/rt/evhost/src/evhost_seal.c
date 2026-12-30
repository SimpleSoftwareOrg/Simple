#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static bool holds_nothing(const evhost *host) {
    uint16_t count = evplan_system_count(&host->plan);
    for (uint16_t system = 0; system < count; system++) {
        if (host->waits[system].held || evinbox_count(&host->inboxes[system]) > 0) return false;
    }
    return !host->searching;
}

void evhost_hurry(evhost *host, bool hurry) {
    if (host != NULL) host->hurried = hurry;
}

bool evhost_seal(evhost *host) {
    if (host == NULL || !host->open || host->delivering || host->starting || !holds_nothing(host)) return false;
    host->sealed = true;
    return true;
}

void evhost_unseal(evhost *host) {
    if (host == NULL) return;
    host->sealed = false;
    host->written_late = false;
}

bool evhost_written_late(const evhost *host) {
    return host != NULL && host->written_late;
}

evhost_rc evhost_refuse_late(evhost *host) {
    host->written_late = true;
    return EVHOST_SEALED;
}
