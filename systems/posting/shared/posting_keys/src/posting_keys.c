#include "systems/posting/shared/posting_keys/posting_keys.h"

#include <stddef.h>

const keybook_rule posting_keys_rules[POSTING_KEYS_ROWS] = {
    {.number = POSTING_KEYS_TELEGRAM_BOT_TEST, .name = "TELEGRAM_BOT_TOKEN_TEST",
     .host_count = 1, .hosts = {"api.telegram.org"},
     .form = KEYBOOK_FORM_BOT_TOKEN, .account = KEYBOOK_ACCOUNT_TEST,
     .service = "Telegram", .title = "Bot token", .hint = "From @BotFather, for the test bot"},
    {.number = POSTING_KEYS_TELEGRAM_BOT_LIVE, .name = "TELEGRAM_BOT_TOKEN",
     .host_count = 1, .hosts = {"api.telegram.org"},
     .form = KEYBOOK_FORM_BOT_TOKEN, .account = KEYBOOK_ACCOUNT_LIVE,
     .service = "Telegram", .title = "Bot token", .hint = "From @BotFather, for the live bot"},
    {.number = POSTING_KEYS_TELEGRAM_BOT_STAFF, .name = "TELEGRAM_STAFF_BOT_TOKEN",
     .host_count = 1, .hosts = {"api.telegram.org"},
     .form = KEYBOOK_FORM_BOT_TOKEN, .account = KEYBOOK_ACCOUNT_STAFF,
     .service = "Telegram", .title = "Bot token", .hint = "From @BotFather, a bot of its own for the staff group"},
};

const keybook_rule *posting_keys_rule(uint32_t number) {
    for (size_t index = 0; index < POSTING_KEYS_ROWS; index++) {
        if (posting_keys_rules[index].number == number) return &posting_keys_rules[index];
    }
    return NULL;
}
