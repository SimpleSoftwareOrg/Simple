#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_columns/src/posting_columns_internal.h"

static const face_state posting_columns_state_rows[] = {
    {.word = "needs_a_yes", .shown = "Needs a yes", .tone = FACE_NEEDED},
    {.word = "text_is_old", .shown = "Text is old", .tone = FACE_NEEDED},
    {.word = "waits_for_the_others", .shown = "Waits for the others", .tone = FACE_NEEDED},
    {.word = "planned", .shown = "Planned", .tone = FACE_NORMAL},
    {.word = "being_sent", .shown = "Being sent", .tone = FACE_NORMAL},
    {.word = "posted", .shown = "Posted", .tone = FACE_NORMAL},
    {.word = "not_sure", .shown = "Not sure", .tone = FACE_BROKEN},
    {.word = "not_sent", .shown = "Not sent", .tone = FACE_BROKEN},
    {.word = "stopped", .shown = "Stopped", .tone = FACE_BROKEN},
    {.word = "too_late", .shown = "Too late", .tone = FACE_BROKEN},
    {.word = "taken_back", .shown = "Taken back", .tone = FACE_NORMAL},
    {.word = "by_hand", .shown = "By hand", .tone = FACE_NEEDED},
    {.word = "no_address", .shown = "No address", .tone = FACE_BROKEN},
    {.word = "needs_a_new_yes", .shown = "Needs a new yes", .tone = FACE_BROKEN},
    {.word = "no_time_yet", .shown = "No time yet", .tone = FACE_NEEDED},
    {.word = "has_begun", .shown = "Has begun", .tone = FACE_NORMAL},
    {.word = "out_of_date", .shown = "Out of date", .tone = FACE_NEEDED},
    {.word = "no_text", .shown = "No text", .tone = FACE_BROKEN},
    {.word = "waits", .shown = "Waits", .tone = FACE_NEEDED},
    {.word = "switched_off", .shown = "Switched off", .tone = FACE_NEEDED},
    {.word = "quiet_day", .shown = "Quiet day", .tone = FACE_NEEDED},
    {.word = "gone", .shown = "Gone", .tone = FACE_BROKEN},
    {.word = "needs_help", .shown = "Needs help", .tone = FACE_BROKEN},
    {.word = "still_online", .shown = "Taken back, but still online", .tone = FACE_BROKEN},
    {.word = "too_long", .shown = "Too long", .tone = FACE_BROKEN},
    {.word = "no_key", .shown = "No key", .tone = FACE_BROKEN},
};

static const char *const posting_columns_state_longs[] = {
    "Waits for a yes",
    "The event has changed, the text is old",
    "Approved, waits for the others of the week",
    "Planned",
    "Is being sent",
    "Posted",
    "Not known whether it is online. Look at the channel first.",
    "Was not sent",
    "The channel is stopped",
    "Missed its time",
    "Taken back",
    "To be posted by hand",
    "Nobody has said where it goes",
    "Its approval no longer counts",
    "Approved, no time yet",
    "The event has begun",
    "Posted, but no longer wanted as it is",
    "No text could be made",
    "Waits until the older message is settled",
    "The channel is switched off",
    "Its day is a quiet day now",
    "The message is no longer on the channel",
    "The sending stopped and waits for help",
    "Taken back, but still online. Somebody has to delete it on the channel.",
    "Its text is longer than the channel takes",
    "The key for the channel is missing",
};

static const uint8_t posting_columns_group_states[] = {
    POSTING_COLUMNS_STATE_NONE,
    POSTING_COLUMNS_STATE_NEEDS_YES,
    POSTING_COLUMNS_STATE_NEEDS_YES,
    POSTING_COLUMNS_STATE_TEXT_OLD,
    POSTING_COLUMNS_STATE_WAITS_OTHERS,
    POSTING_COLUMNS_STATE_NEEDS_HELP,
    POSTING_COLUMNS_STATE_NOT_SURE,
    POSTING_COLUMNS_STATE_BY_HAND,
    POSTING_COLUMNS_STATE_STOPPED,
    POSTING_COLUMNS_STATE_TOO_LATE,
    POSTING_COLUMNS_STATE_NEEDS_NEW_YES,
    POSTING_COLUMNS_STATE_NOT_SENT,
    POSTING_COLUMNS_STATE_NO_TIME_YET,
    POSTING_COLUMNS_STATE_HAS_BEGUN,
    POSTING_COLUMNS_STATE_OUT_OF_DATE,
    POSTING_COLUMNS_STATE_NO_ADDRESS,
    POSTING_COLUMNS_STATE_STOPPED,
    POSTING_COLUMNS_STATE_WAITS,
    POSTING_COLUMNS_STATE_SWITCHED_OFF,
    POSTING_COLUMNS_STATE_QUIET_DAY,
    POSTING_COLUMNS_STATE_NOT_SENT,
};

static const posting_columns_channel_pair posting_columns_channel_rows[] = {
    {.word = "on", .shown = "On"},
    {.word = "off", .shown = "Off"},
    {.word = "stopped", .shown = "Stopped"},
    {.word = "by_hand", .shown = "By hand"},
    {.word = "disabled", .shown = "Disabled"},
};

_Static_assert(sizeof posting_columns_state_rows / sizeof posting_columns_state_rows[0] == POSTING_COLUMNS_STATE_COUNT,
               "posting_columns_state_rows holds an entry for each state");
_Static_assert(sizeof posting_columns_state_longs / sizeof posting_columns_state_longs[0] == POSTING_COLUMNS_STATE_COUNT,
               "posting_columns_state_longs holds an entry for each state");
_Static_assert(sizeof posting_columns_group_states / sizeof posting_columns_group_states[0] == POSTING_COLUMNS_GROUPS,
               "posting_columns_group_states holds 21 entries");
_Static_assert(sizeof posting_columns_channel_rows / sizeof posting_columns_channel_rows[0] == POSTING_COLUMNS_CHANNEL_DISABLED,
               "posting_columns_channel_rows holds 5 entries");

const face_states posting_columns_states = {
    .rows = posting_columns_state_rows,
    .count = POSTING_COLUMNS_STATE_COUNT,
};

uint8_t posting_columns_state_of_group(uint8_t group) {
    if (group >= POSTING_COLUMNS_GROUPS) {
        return POSTING_COLUMNS_STATE_NONE;
    }
    return posting_columns_group_states[group];
}

const char *posting_columns_state_word(uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) {
        return NULL;
    }
    return posting_columns_state_rows[state - 1u].word;
}

const char *posting_columns_state_short(uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) {
        return NULL;
    }
    return posting_columns_state_rows[state - 1u].shown;
}

const char *posting_columns_state_long(uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) {
        return NULL;
    }
    return posting_columns_state_longs[state - 1u];
}

const char *posting_columns_state_waiting(uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_NEEDS_YES) {
        return "Needs a look";
    }
    return posting_columns_state_long(state);
}

uint8_t posting_columns_state_tone(uint8_t state) {
    if (state == POSTING_COLUMNS_STATE_NONE || state > POSTING_COLUMNS_STATE_COUNT) {
        return 0u;
    }
    return posting_columns_state_rows[state - 1u].tone;
}

const posting_columns_channel_pair *posting_columns_channel_pair_of(uint8_t state) {
    if (state < POSTING_COLUMNS_CHANNEL_ON || state > POSTING_COLUMNS_CHANNEL_DISABLED) {
        return NULL;
    }
    return &posting_columns_channel_rows[state - 1u];
}

const char *posting_columns_channel_state_word(uint8_t state) {
    const posting_columns_channel_pair *pair = posting_columns_channel_pair_of(state);
    if (pair == NULL) {
        return NULL;
    }
    return pair->word;
}
