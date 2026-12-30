#ifndef LIB_RT_EVREACH_EVREACH_H
#define LIB_RT_EVREACH_EVREACH_H

#include "lib/rt/evwire/evwire.h"

__attribute__((warn_unused_result)) evwire_finding evreach_check(const evwire_args *args, evwire_report *report);

#endif
