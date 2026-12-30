#ifndef APPS_FACTORY_KEYFILES_FACTORY_LEAKS_H
#define APPS_FACTORY_KEYFILES_FACTORY_LEAKS_H

#include "apps/factory/keyfiles/factory_model.h"

__attribute__((warn_unused_result)) const char *factory_leaks_refusal(const factory_model_port *port, const char *scan);

#endif
