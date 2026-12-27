#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

enum { SAID_SETTING = 0x03, SAID_DESCRIPTOR = 0x0c, SAID_DESCRIPTOR_LAST = 0x10, SAID_ALL = 0x1f, SAID_DESCRIPTOR_SHIFT = 2 };

static uint8_t setting_of(uint8_t said) {
    return said & SAID_SETTING;
}

static uint8_t descriptor_of(uint8_t said) {
    return (said & SAID_DESCRIPTOR) >> SAID_DESCRIPTOR_SHIFT;
}

static bool is_mode(uint8_t mode) {
    return mode >= POSTING_CHANNEL_MODE_API && mode <= POSTING_CHANNEL_MODE_DESK;
}

static bool is_by_hand(uint8_t mode) {
    return is_mode(mode) && mode != POSTING_CHANNEL_MODE_API;
}

static uint8_t joined(uint8_t setting, uint8_t descriptor, uint8_t last) {
    return (setting | (descriptor << SAID_DESCRIPTOR_SHIFT) | last) & SAID_ALL;
}

uint8_t posting_channel_mode_by_setting(uint8_t said, uint8_t mode) {
    return is_mode(mode) ? joined(mode, descriptor_of(said), 0) : said;
}

uint8_t posting_channel_mode_by_descriptor(uint8_t said, uint8_t mode) {
    return is_mode(mode) ? joined(setting_of(said), mode, SAID_DESCRIPTOR_LAST) : said;
}

uint8_t posting_channel_mode_of(uint8_t said) {
    const bool is_descriptor = is_by_hand(descriptor_of(said));
    if (is_by_hand(setting_of(said)) && !(is_descriptor && (said & SAID_DESCRIPTOR_LAST) != 0)) return setting_of(said);
    return is_descriptor || setting_of(said) == 0 ? descriptor_of(said) : setting_of(said);
}

uint8_t posting_channel_mode_service(uint8_t last, uint8_t mode, uint8_t named) {
    return named != 0 || mode == POSTING_CHANNEL_MODE_API ? named : last;
}

posting_channel_mode_side posting_channel_mode_held_by(uint8_t said) {
    if (is_by_hand(setting_of(said)) && descriptor_of(said) == POSTING_CHANNEL_MODE_API) return POSTING_CHANNEL_MODE_SETTING;
    if (is_by_hand(descriptor_of(said)) && setting_of(said) == POSTING_CHANNEL_MODE_API) return POSTING_CHANNEL_MODE_DESCRIPTOR;
    return POSTING_CHANNEL_MODE_NO_SIDE;
}

bool posting_channel_mode_hands_over(uint8_t mode) {
    return is_by_hand(mode);
}

bool posting_channel_mode_keeps_back(const posting_channel_mode_change *change, int64_t due_utc) {
    return is_by_hand(change->was) && !is_by_hand(change->now) && due_utc <= change->now_utc;
}
