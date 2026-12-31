#ifndef LIB_DRV_ROOTSETUP_ROOTDRIVER_H
#define LIB_DRV_ROOTSETUP_ROOTDRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvport.h"

struct root_crew;
struct root_memory;
struct root_wiring;
struct root_wish;

typedef enum {
    ROOT_DRIVER_SOCKET = 1,
    ROOT_DRIVER_HTTPS,
    ROOT_DRIVER_BLOBS,
    ROOT_DRIVER_CONSOLE,
    ROOT_DRIVER_CLOCK,
    ROOT_DRIVER_DROP,
    ROOT_DRIVER_MEDIA,
    ROOT_DRIVER_EXPORTS,
    ROOT_DRIVER_HOOKS,
    ROOT_DRIVER_KEYS,
    ROOT_DRIVER_PAGES,
    ROOT_DRIVER_STORE,
    ROOT_DRIVER_LINE
} root_driver;

typedef bool (*root_driver_start_fn)(const struct root_crew *crew);
typedef drv (*root_driver_port_fn)(const struct root_crew *crew);
typedef bool (*root_driver_wire_fn)(struct root_wiring *wiring, const ev_system *system,
                                    const struct root_wish *wish);
typedef const drv_inlet *(*root_driver_inlet_fn)(const struct root_memory *memory);

typedef struct root_driver_spec {
    uint8_t driver_id;
    uint8_t slot;
    bool takes_settle;
    bool reserved;
    const char *failure;
    root_driver_start_fn start;
    root_driver_port_fn port;
    root_driver_wire_fn wire;
    root_driver_inlet_fn inlet;
} root_driver_spec;

#endif
