#ifndef TOOLS_CREW_EXAMPLES_03_SRC_LAMPBOOK_GLUE_H
#define TOOLS_CREW_EXAMPLES_03_SRC_LAMPBOOK_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "tools/crew/examples/03/lampbook.h"

void lampbook_lights_on_turned(lamp_lights *state, const ev_head *head, const lamp_turned *event);

#endif
