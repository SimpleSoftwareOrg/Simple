#ifndef APPS_FACTORY_KEYFILES_FACTORY_LOGIN_H
#define APPS_FACTORY_KEYFILES_FACTORY_LOGIN_H

#include "apps/factory/keyfiles/factory_model.h"
#include "lib/base/core/buf.h"

enum { FACTORY_LOGIN_OTHERS = 077 };

__attribute__((warn_unused_result)) bool factory_login_refused(const factory_model_port *port, const char *file, core_buf_t *said);

#endif
