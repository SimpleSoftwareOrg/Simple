#ifndef APPS_FACTORY_ROOT_FACTORY_AGENT_H
#define APPS_FACTORY_ROOT_FACTORY_AGENT_H

#include <stdbool.h>

#include "apps/factory/container/container.h"
#include "lib/base/core/str.h"

typedef struct factory_agent {
    char image[CONTAINER_IMAGE_MAX + 1];
} factory_agent;

extern const char factory_agent_image_setting[];
extern const char factory_agent_image_failure[];

bool factory_agent_image(factory_agent *agent, core_str_t value);
container_spec factory_agent_spec(const factory_agent *agent);

#endif
