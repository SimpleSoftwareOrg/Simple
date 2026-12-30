#ifndef LIB_SIM_PASSKEYSIM_TESTS_PASSKEYSIM_KIT_H
#define LIB_SIM_PASSKEYSIM_TESTS_PASSKEYSIM_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/passkeydata/passkeydata.h"
#include "lib/sim/passkeysim/passkeysim.h"

enum {
    PASSKEYSIM_KIT_TYPE = 1 << 0,
    PASSKEYSIM_KIT_CHALLENGE = 1 << 1,
    PASSKEYSIM_KIT_ORIGIN = 1 << 2,
    PASSKEYSIM_KIT_FRAME = 1 << 3,
    PASSKEYSIM_KIT_ADDRESS = 1 << 4,
    PASSKEYSIM_KIT_VERIFIED = 1 << 5,
    PASSKEYSIM_KIT_BACKUP = 1 << 6,
    PASSKEYSIM_KIT_OTHER_FLAGS = 1 << 7,
    PASSKEYSIM_KIT_COUNTER = 1 << 8,
    PASSKEYSIM_KIT_KEY = 1 << 9,
    PASSKEYSIM_KIT_UNREAD = 1 << 10
};

__attribute__((warn_unused_result)) passkeysim_request passkeysim_kit_request(uint8_t first_byte, passkeysim_fault fault);

__attribute__((warn_unused_result)) uint32_t passkeysim_kit_differences(const passkeysim_answer *left, const passkeysim_answer *right);

__attribute__((warn_unused_result)) bool passkeysim_kit_signature_good(const passkeysim_answer *made, const passkeysim_answer *touched);

#endif
