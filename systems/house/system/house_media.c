#include <stddef.h>

#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/system/house_system.h"

uint32_t house_media_fate(const void *context, const unsigned char *hash) {
    const ev_system *system = context;
    if (system == NULL) return CASES_MEDIA_UNKNOWN;
    const cases_media_state *media = system->subsystems[HOUSE_CASES_SLOT - 1].instances[HOUSE_CASES_MEDIA_AT].state;
    return media == NULL ? CASES_MEDIA_UNKNOWN : cases_media_fate(&media->book, hash);
}
