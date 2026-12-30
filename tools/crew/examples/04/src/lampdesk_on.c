#include <stddef.h>

#include "tools/crew/examples/04/src/lampdesk_glue.h"

void lampdesk_on_asked(const ev_view *view, const ev_head *head, const lamp_asked *event, ev_out *out) {
    const lamp_lights *lights = lampdesk_read_lights(view);
    lamp_told told = {.ticket = event->ticket, .lamp = event->lamp, .state = LAMP_UNKNOWN};
    (void)head;
    if (lights != NULL && event->lamp >= 1 && event->lamp <= LAMP_COUNT) told.state = lights->state[event->lamp - 1];
    (void)lampdesk_emit_told(out, &told);
}
