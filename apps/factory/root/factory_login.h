#ifndef APPS_FACTORY_ROOT_FACTORY_LOGIN_H
#define APPS_FACTORY_ROOT_FACTORY_LOGIN_H

#include "apps/factory/root/factory_model.h"

enum { FACTORY_LOGIN_OTHERS = 077 };

const char *factory_login_refusal(const factory_model_port *port, const char *file);

#endif
