#include "lib/ds/emptyrule/tests/emptyrule_kit.h"

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/emptyrule/emptyrule.h"

static const int64_t KIT_NOW_MS = 3600000000;

emptyrule_time emptyrule_kit_after(int64_t ms) {
    return (emptyrule_time){true, KIT_NOW_MS + ms};
}

emptyrule_question emptyrule_kit_question(const emptyrule_need *needs, uint32_t count) {
    return (emptyrule_question){
        .limit =
            {
                .early_end = emptyrule_kit_after(4 * EMPTYRULE_KIT_HOUR_MS),
                .late_end = emptyrule_kit_after(6 * EMPTYRULE_KIT_HOUR_MS),
                .reset = emptyrule_kit_after(10 * EMPTYRULE_KIT_HOUR_MS),
                .used_known = true,
                .used_ppm = 700000,
            },
        .needs = needs,
        .count = count,
        .now_ms = KIT_NOW_MS,
    };
}
