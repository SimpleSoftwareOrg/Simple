#include "systems/posting/shared/posting_halt/posting_halt.h"

enum {
    HALT_ROW_NO_RIGHT = 4,
    HALT_ROW_UNCLEAR = 5,
    HALT_ROW_NO_RIGHT_TO_KEY = 6,
    HALT_ROW_NOT_IN_STORE = 7,
    HALT_ROWS = 8,
    HALT_HTTP_BAD_REQUEST = 400,
    HALT_HTTP_FORBIDDEN = 403
};

typedef struct halt_row {
    char word[POSTING_HALT_WORD_BYTES];
    char step[POSTING_HALT_STEP_BYTES];
} halt_row;

static const halt_row halt_rows[HALT_ROWS] = {
    {"none", ""},
    {"the key is wrong or has expired", "put the right key in place"},
    {"not configured", "put the key in place"},
    {"repeated failure", "look at the last failure"},
    {"no right to post there",
     "give the bot or the account the right to post (on Telegram: make the bot an administrator of the channel)"},
    {"the key, the channel's number or the right to post was refused",
     "check the key, the channel's number and the right to post (on Telegram: the bot is an administrator of the channel)"},
    {"the key store does not let Simple read a key it needs", "give Simple the right to read its keys in the key store"},
    {"its key is missing in the key store", "add the key in the key store"},
};

static const halt_row *halt_row_of(uint8_t reason, uint16_t http_status) {
    if (reason == POSTING_HALT_NO_RIGHT_TO_KEY) return &halt_rows[HALT_ROW_NO_RIGHT_TO_KEY];
    if (reason == POSTING_HALT_NOT_IN_STORE) return &halt_rows[HALT_ROW_NOT_IN_STORE];
    if (reason > POSTING_HALT_REPEATED_FAILURE) return &halt_rows[POSTING_HALT_NONE];
    if (reason != POSTING_HALT_KEY_REFUSED) return &halt_rows[reason];
    if (http_status == HALT_HTTP_FORBIDDEN) return &halt_rows[HALT_ROW_NO_RIGHT];
    if (http_status == HALT_HTTP_BAD_REQUEST) return &halt_rows[HALT_ROW_UNCLEAR];
    return &halt_rows[POSTING_HALT_KEY_REFUSED];
}

bool posting_halt_ends_by_itself(uint8_t reason) {
    return reason == POSTING_HALT_NO_RIGHT_TO_KEY || reason == POSTING_HALT_NOT_IN_STORE;
}

posting_halt_next posting_halt_next_of(uint8_t reason, bool is_switched_on) {
    if (!posting_halt_ends_by_itself(reason)) return POSTING_HALT_NEXT_PERSON;
    return is_switched_on ? POSTING_HALT_NEXT_GOES_ON : POSTING_HALT_NEXT_STAYS_OFF;
}

static const char HALT_NEXT_WORDS[POSTING_HALT_NEXT_STAYS_OFF + 1][POSTING_HALT_NEXT_BYTES] = {
    [POSTING_HALT_NEXT_PERSON] = ", then switch the channel on again",
    [POSTING_HALT_NEXT_GOES_ON] = "; then the channel goes on by itself",
    [POSTING_HALT_NEXT_STAYS_OFF] = "; the channel stays off until a person switches it on"
};

static const char HALT_BOT[POSTING_HALT_BOT_BYTES] = " (this channel posts with the test bot, key TELEGRAM_BOT_TOKEN_TEST)";

const char *posting_halt_next_words(posting_halt_next next) {
    return next <= POSTING_HALT_NEXT_STAYS_OFF ? HALT_NEXT_WORDS[next] : HALT_NEXT_WORDS[POSTING_HALT_NEXT_PERSON];
}

const char *posting_halt_word(uint8_t reason, uint16_t http_status) {
    return halt_row_of(reason, http_status)->word;
}

const char *posting_halt_step(uint8_t reason, uint16_t http_status) {
    return halt_row_of(reason, http_status)->step;
}

const char *posting_halt_bot(uint8_t reason, bool is_test) {
    if (!is_test || (reason != POSTING_HALT_KEY_REFUSED && reason != POSTING_HALT_NOT_CONFIGURED && reason != POSTING_HALT_NOT_IN_STORE)) return "";
    return HALT_BOT;
}
