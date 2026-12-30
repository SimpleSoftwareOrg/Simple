#ifndef APPS_FACTORY_ROOT_FACTORY_SETTINGS_H
#define APPS_FACTORY_ROOT_FACTORY_SETTINGS_H

#include <stdint.h>

#include "lib/drv/rootsetup/rootsetting.h"

enum { FACTORY_SETTINGS = 7 };

extern const root_setting factory_settings[FACTORY_SETTINGS];

__attribute__((warn_unused_result)) uint8_t factory_settings_watch(root_setting_job *job, uint8_t watch);

#endif
