#include "tools/crew/examples/03/src/lampbook_glue.h"

void lampbook_lights_on_turned(lamp_lights *state, const ev_head *head, const lamp_turned *event) {
    (void)head;
    if (event->lamp < 1 || event->lamp > LAMP_COUNT) return;
    if (event->state != LAMP_OFF && event->state != LAMP_ON) return;
    state->state[event->lamp - 1] = event->state;
    state->turns++;
}
