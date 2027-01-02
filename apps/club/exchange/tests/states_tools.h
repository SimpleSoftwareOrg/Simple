#ifndef APPS_CLUB_EXCHANGE_TESTS_STATES_TOOLS_H
#define APPS_CLUB_EXCHANGE_TESTS_STATES_TOOLS_H

#include "lib/drv/root/root.h"
#include "lib/view/declare/declare.h"

typedef void (*states_change)(declare_action *actions, uint16_t count);

__attribute__((warn_unused_result)) const root_config *states_tools_changed(const root_config *config, states_change change);
void states_other_texts(declare_action *actions, uint16_t count);
void states_one_retired(declare_action *actions, uint16_t count);

#endif
