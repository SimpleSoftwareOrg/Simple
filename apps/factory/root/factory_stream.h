#ifndef APPS_FACTORY_ROOT_FACTORY_STREAM_H
#define APPS_FACTORY_ROOT_FACTORY_STREAM_H

#include <stdbool.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/uistream/uistream.h"
#include "lib/io/posix_unix/posix_unix.h"

enum {
    FACTORY_DRIVERS = 10,
    FACTORY_STREAM_ID = 9,
    FACTORY_STREAM_SLOT = 7,
    FACTORY_SOCKET_SLOT = 9,
    FACTORY_STREAM_MODE = 0600
};

extern root_driver_spec factory_drivers[FACTORY_DRIVERS];

__attribute__((warn_unused_result)) bool factory_drivers_ready(void);
void factory_stream_use(const punix_sys_t *sys, void *sys_ctx);
__attribute__((warn_unused_result)) bool factory_screens_ready(const evhost *host);
__attribute__((warn_unused_result)) uistream_screens factory_screens_port(void);

#endif
