#include "apps/factory/keyfiles/factory_login.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static void login_put(core_buf_t *said, const char *words) {
    core_buf_put_str(said, core_str_from_cstr(words));
}

static bool login_open_to_others(const factory_model_port *port, const char *file) {
    int64_t descriptor = port->sys->open_read(port->ctx, file);
    int64_t mode;
    if (descriptor < 0) return false;
    mode = port->sys->mode_of(port->ctx, descriptor);
    port->sys->close(port->ctx, descriptor);
    return mode >= 0 && ((uint64_t)mode & FACTORY_LOGIN_OTHERS) != 0u;
}

bool factory_login_refused(const factory_model_port *port, const char *file, core_buf_t *said) {
    if (!login_open_to_others(port, file)) return false;
    login_put(said, "factory: the gh login file is open to the group or to others; close it with: chmod 600 '");
    login_put(said, file);
    login_put(said, "'\n");
    return true;
}
