#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/ds/askbook/askbook.h"
#include "lib/ds/askbook/src/askbook_internal.h"

static bool is_alone(const askbook_ask *ask) {
    askbook_how how = ask->settled.how;
    return how == ASKBOOK_BY_SILENCE || how == ASKBOOK_BY_LIMIT || how == ASKBOOK_BY_AGENT || how == ASKBOOK_BY_STANDING_YES;
}

bool askbook_has_way_back(const askbook_ask *ask) {
    return is_alone(ask) && ask->question.undo == ASKBOOK_CAN_BE_UNDONE;
}

const askbook_ask *askbook_alone(const askbook *book, uint64_t since_s, uint64_t after) {
    const askbook_ask *next = NULL;
    for (uint32_t index = 0; index < book->count; index++) {
        const askbook_ask *ask = &book->asks[index];
        if (!is_alone(ask) || ask->settled.time_s < since_s || ask->settled.number <= after) continue;
        if (next == NULL || ask->settled.number < next->settled.number) next = ask;
    }
    return next;
}
