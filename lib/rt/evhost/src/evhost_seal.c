#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/src/evhost_internal.h"

evhost_rc evhost_may_write(evhost *host) {
    if (host == NULL) return EVHOST_ARG;
    if (!host->open) return EVHOST_NOT_OPEN;
    if (host->sealed) return evhost_refuse_late(host);
    return host->delivering || host->starting ? EVHOST_ARG : EVHOST_OK;
}

void evhost_hurry(evhost *host, bool hurry) {
    if (host != NULL) host->hurried = hurry;
}

bool evhost_seal(evhost *host) {
    if (host == NULL || !host->open || host->delivering || host->starting || host->searching) return false;
    if (evhost_has_input(host) || evhost_inbox_left(host)) return false;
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
