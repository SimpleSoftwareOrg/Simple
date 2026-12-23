#ifndef APPS_FACTORY_SAID_SRC_SAID_EVENT_H
#define APPS_FACTORY_SAID_SRC_SAID_EVENT_H

#include "apps/factory/said/said_work.h"

void said_take_line(said_work *work, core_str_t line);
void said_lose_line(said_work *work);
void said_finish_message(said_work *work);

#endif
