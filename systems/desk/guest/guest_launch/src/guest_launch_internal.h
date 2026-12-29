#ifndef SYSTEMS_DESK_GUEST_GUEST_LAUNCH_SRC_GUEST_LAUNCH_INTERNAL_H
#define SYSTEMS_DESK_GUEST_GUEST_LAUNCH_SRC_GUEST_LAUNCH_INTERNAL_H

#include "systems/desk/guest/guest_launch/guest_launch.h"

__attribute__((warn_unused_result)) uint32_t guest_launch_apart_status(const guest_launch_settings *settings);
__attribute__((warn_unused_result)) uint32_t guest_launch_check_settings(const guest_launch_settings *settings);

#endif
