#ifndef APPS_DESK_MAPS_DESK_MAPS_H
#define APPS_DESK_MAPS_DESK_MAPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/guestmon/guestmon.h"
#include "systems/desk/guest/catalog/guest_catalog.h"

enum { DESK_APP_SECRET_NAME_MAX = 64 };

extern const uint16_t desk_app_key_map[GUEST_KEY_MAX + 1u];

__attribute__((warn_unused_result)) bool desk_app_secret_name_ok(core_str_t name);
__attribute__((warn_unused_result)) bool desk_app_scale_coord(uint32_t pos, uint32_t dim, uint16_t *out_scaled);
__attribute__((warn_unused_result)) bool desk_app_map_key(uint16_t desk_key, uint16_t *out_driver_key);

#endif
