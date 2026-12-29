#ifndef APPS_FACTORY_PROJECTS_PROJECTS_SETTING_H
#define APPS_FACTORY_PROJECTS_PROJECTS_SETTING_H

#include <stdint.h>

#include "apps/factory/projects/projects.h"
#include "lib/drv/rootsetup/rootsetting.h"

__attribute__((warn_unused_result)) uint8_t projects_setting(const projects_list *list, uint32_t place, root_setting_job *job);

#endif
