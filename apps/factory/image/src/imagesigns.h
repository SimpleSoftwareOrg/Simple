#ifndef APPS_FACTORY_IMAGE_SRC_IMAGESIGNS_H
#define APPS_FACTORY_IMAGE_SRC_IMAGESIGNS_H

#include <stdbool.h>

#include "lib/fmt/agentrow/agentrow.h"

__attribute__((warn_unused_result)) bool imagesigns_say(core_buf_t *into, core_str_t program, core_str_t output);

#endif
