#ifndef APPS_FACTORY_LOOP_WORK_STATUS_LOOPSTATUS_H
#define APPS_FACTORY_LOOP_WORK_STATUS_LOOPSTATUS_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/loop/work/desk/loopdesk.h"

__attribute__((warn_unused_result)) bool loopwork_status(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_knows(loopwork *work, int64_t issue, bool *known);

#endif
