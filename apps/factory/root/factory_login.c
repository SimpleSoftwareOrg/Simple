#include "apps/factory/root/factory_login.h"

#include <stddef.h>

static const char login_wide[] = "factory: the gh login file hosts.yml is open to others; set its mode to 0600\n";

const char *factory_login_refusal(const factory_model_port *port, const char *file) {
    int64_t descriptor;
    int64_t mode;
    if (port == NULL || port->sys == NULL || file == NULL) return login_wide;
    descriptor = port->sys->open_read(port->ctx, file);
    if (descriptor < 0) return NULL;
    mode = port->sys->mode_of(port->ctx, descriptor);
    port->sys->close(port->ctx, descriptor);
    return mode >= 0 && ((uint64_t)mode & FACTORY_LOGIN_OTHERS) != 0u ? login_wide : NULL;
}
