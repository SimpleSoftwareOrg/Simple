#ifndef APPS_FACTORY_LOOP_WORK_LOOPWORK_H
#define APPS_FACTORY_LOOP_WORK_LOOPWORK_H

#include "apps/factory/loop/work/desk/loopdesk.h"

__attribute__((warn_unused_result)) bool loopwork_open(loopwork *work, const loopworld *world);
__attribute__((warn_unused_result)) bool loopwork_read_settings(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_read_journal(loopwork *work, bool repair);
void loopwork_round(loopwork *work);
__attribute__((warn_unused_result)) bool loopwork_clean(loopwork *work);

#endif
