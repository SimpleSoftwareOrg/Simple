#ifndef SYSTEMS_POSTING_SHARED_POSTING_HALT_POSTING_HALT_H
#define SYSTEMS_POSTING_SHARED_POSTING_HALT_POSTING_HALT_H

#include <stdbool.h>
#include <stdint.h>

enum {
    POSTING_HALT_NONE = 0,
    POSTING_HALT_KEY_REFUSED = 1,
    POSTING_HALT_NOT_CONFIGURED = 2,
    POSTING_HALT_REPEATED_FAILURE = 3,
    POSTING_HALT_NO_RIGHT_TO_KEY = 9,
    POSTING_HALT_NOT_IN_STORE = 10
};

__attribute__((warn_unused_result)) bool posting_halt_ends_by_itself(uint8_t reason);
__attribute__((warn_unused_result)) const char *posting_halt_word(uint8_t reason, uint16_t http_status);
__attribute__((warn_unused_result)) const char *posting_halt_step(uint8_t reason, uint16_t http_status);
__attribute__((warn_unused_result)) const char *posting_halt_bot(uint8_t reason, bool is_test);

#endif
