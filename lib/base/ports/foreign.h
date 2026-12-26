#ifndef LIB_BASE_PORTS_FOREIGN_H
#define LIB_BASE_PORTS_FOREIGN_H

#include <stddef.h>

#include "lib/base/core/str.h"

typedef enum ports_foreign_err {
    PORTS_FOREIGN_OK = 0,
    PORTS_FOREIGN_E_ARG,
    PORTS_FOREIGN_E_NOT_FOUND,
    PORTS_FOREIGN_E_NOT_PLAIN,
    PORTS_FOREIGN_E_TOO_BIG,
    PORTS_FOREIGN_E_IO
} ports_foreign_err;

typedef struct ports_foreign_room {
    unsigned char *bytes;
    size_t cap;
    size_t len;
} ports_foreign_room;

typedef struct ports_foreign_ops {
    ports_foreign_err (*read_once)(void *context, core_str_t name, ports_foreign_room *room);
} ports_foreign_ops;

typedef struct ports_foreign {
    const ports_foreign_ops *ops;
    void *context;
} ports_foreign;

#endif
