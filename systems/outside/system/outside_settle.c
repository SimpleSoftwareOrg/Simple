#include "systems/outside/shared/outside_steady/outside_steady.h"
#include "systems/outside/system/outside_system.h"

size_t outside_settle_icash(unsigned char *bytes, size_t len) {
    return outside_steady_icash(bytes, len);
}

size_t outside_settle_d1(unsigned char *bytes, size_t len) {
    return outside_steady_d1(bytes, len);
}
