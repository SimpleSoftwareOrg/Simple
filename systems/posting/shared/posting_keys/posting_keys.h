#ifndef SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_H
#define SYSTEMS_POSTING_SHARED_POSTING_KEYS_POSTING_KEYS_H

#include <stdint.h>

#include "lib/fmt/keybook/keybook.h"

enum {
    POSTING_KEYS_TELEGRAM_BOT_TEST = 1,
    POSTING_KEYS_TELEGRAM_BOT_LIVE = 2,
    POSTING_KEYS_TELEGRAM_BOT_STAFF = 3,
    POSTING_KEYS_ROWS = 3
};

extern const keybook_rule posting_keys_rules[POSTING_KEYS_ROWS];

__attribute__((warn_unused_result)) const keybook_rule *posting_keys_rule(uint32_t number);

#endif
