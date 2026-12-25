#ifndef TOOLS_CREW_EXAMPLES_04_SRC_LAMPDESK_GLUE_H
#define TOOLS_CREW_EXAMPLES_04_SRC_LAMPDESK_GLUE_H

#include <stdbool.h>

#include "lib/rt/evcontract/evcontract.h"
#include "tools/crew/examples/02/lamp_catalog.h"

const lamp_lights *lampdesk_read_lights(const ev_view *view);
bool lampdesk_emit_told(ev_out *out, const lamp_told *event);
void lampdesk_on_asked(const ev_view *view, const ev_head *head, const lamp_asked *event, ev_out *out);

#endif
