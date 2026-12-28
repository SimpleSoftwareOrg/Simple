#ifndef APPS_FACTORY_LOOP_WORK_LOOPWORK_H
#define APPS_FACTORY_LOOP_WORK_LOOPWORK_H

#include "apps/factory/loop/work/desk/loopdesk.h"

bool loopwork_open(loopwork *work, const loopworld *world);
bool loopwork_read_settings(loopwork *work);
bool loopwork_read_journal(loopwork *work, bool repair);
void loopwork_round(loopwork *work);
bool loopwork_clean(loopwork *work);
bool loopwork_status(loopwork *work);

#endif
