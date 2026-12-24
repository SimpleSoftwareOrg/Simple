#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/roomrule/roomrule.h"

roomrule_reason roomrule_lets(const roomrule_answer *answer, const roomrule_start *start) {
    if (answer->closed == ROOMRULE_UNKNOWN) return ROOMRULE_UNKNOWN;
    if (answer->only_small && start->memory_kib >= ROOMRULE_SMALL_KIB) return ROOMRULE_MEMORY_PRESSURE;
    if (start->written_kib <= ROOMRULE_HEAVY_KIB || answer->writers != 0) return ROOMRULE_OPEN;
    return answer->brake.closed ? ROOMRULE_DISK_PRESSURE : ROOMRULE_WRITERS_FULL;
}
