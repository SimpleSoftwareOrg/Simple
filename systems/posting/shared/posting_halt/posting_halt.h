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

enum { POSTING_HALT_WORD_BYTES = 72, POSTING_HALT_STEP_BYTES = 128, POSTING_HALT_NEXT_BYTES = 64, POSTING_HALT_BOT_BYTES = 80 };

typedef enum posting_halt_next {
    POSTING_HALT_NEXT_PERSON = 0,
    POSTING_HALT_NEXT_GOES_ON = 1,
    POSTING_HALT_NEXT_STAYS_OFF = 2
} posting_halt_next;

__attribute__((warn_unused_result)) bool posting_halt_ends_by_itself(uint8_t reason);
__attribute__((warn_unused_result)) posting_halt_next posting_halt_next_of(uint8_t reason, bool is_switched_on);
__attribute__((warn_unused_result)) const char *posting_halt_next_words(posting_halt_next next);
__attribute__((warn_unused_result)) const char *posting_halt_word(uint8_t reason, uint16_t http_status);
__attribute__((warn_unused_result)) const char *posting_halt_step(uint8_t reason, uint16_t http_status);
__attribute__((warn_unused_result)) const char *posting_halt_bot(uint8_t reason, bool is_test);

#endif
