#include "lib/mod/looks/looks.h"

static bool answers(const looks_asked *asked, const looks_noted *noted) {
    if (asked->tap != noted->tap || asked->event != noted->event || asked->system != noted->system) return false;
    if (asked->person != noted->person || asked->kind != noted->kind || asked->why != noted->why) return false;
    return noted->answer != LOOKS_OPENED || asked->asker_class == LOOKS_ASKER_PERSON;
}

void looks_begin(looks_wait *wait, const looks_asked *asked) {
    *wait = (looks_wait){.asked = *asked, .waits = 1};
}

bool looks_may_open(looks_wait *waits, uint32_t count, const looks_noted *noted, uint32_t *place) {
    for (*place = 0; *place < count; (*place)++) {
        looks_wait *wait = &waits[*place];
        if (wait->waits == 0u || !answers(&wait->asked, noted)) continue;
        wait->waits = 0;
        return noted->answer == LOOKS_OPENED;
    }
    return false;
}
