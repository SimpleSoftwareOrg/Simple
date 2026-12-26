#include "systems/posting/shared/posting_last_look/posting_last_look.h"

#include <string.h>

#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static bool channel_fits(uint8_t channel) {
    return channel >= 1u && channel <= POSTING_LAST_LOOK_CHANNELS;
}

static posting_last_look_date *find_date(posting_last_look_book *book, int32_t local_day) {
    for (uint32_t index = 0; index < POSTING_LAST_LOOK_DATES; index++) {
        if (book->dates[index].is_used != 0 && book->dates[index].local_day == local_day) return &book->dates[index];
    }
    return NULL;
}

void posting_last_look_switch(posting_last_look_book *book, uint8_t channel, bool is_on) {
    if (channel_fits(channel)) book->channels[channel - 1u].is_switched_off = is_on ? 0u : 1u;
}

void posting_last_look_enabled(posting_last_look_book *book, uint8_t channel, bool is_enabled) {
    if (channel_fits(channel)) book->channels[channel - 1u].is_disabled = is_enabled ? 0u : 1u;
}

void posting_last_look_limit(posting_last_look_book *book, uint32_t limit_s) {
    if (posting_missed_limit_valid(limit_s)) book->missed_limit_s = limit_s;
}

void posting_last_look_date_quiet(posting_last_look_book *book, int32_t local_day, uint64_t order) {
    if (local_day < 0 || local_day > POSTING_ZONE_LAST_DAY || find_date(book, local_day) != NULL) return;
    for (uint32_t index = 0; index < POSTING_LAST_LOOK_DATES; index++) {
        if (book->dates[index].is_used != 0) continue;
        book->dates[index] = (posting_last_look_date){.order = order, .local_day = local_day, .is_used = 1u};
        return;
    }
}

void posting_last_look_date_open(posting_last_look_book *book, int32_t local_day) {
    posting_last_look_date *date = find_date(book, local_day);
    if (date != NULL) memset(date, 0, sizeof *date);
}

static bool has_weekday(uint8_t days, uint32_t weekday) {
    return ((days >> weekday) & 1u) != 0;
}

void posting_last_look_weekdays(posting_last_look_book *book, uint8_t channel, uint8_t quiet_weekdays, uint64_t order) {
    posting_last_look_channel *row;
    if (!channel_fits(channel)) return;
    row = &book->channels[channel - 1u];
    for (uint32_t weekday = 0; weekday < POSTING_LAST_LOOK_WEEKDAYS; weekday++) {
        if (!has_weekday(quiet_weekdays, weekday)) row->weekday_order[weekday] = 0;
        else if (!has_weekday(row->quiet_weekdays, weekday)) row->weekday_order[weekday] = order;
    }
    row->quiet_weekdays = quiet_weekdays;
}

static bool turned_quiet(const posting_last_look_book *book, const posting_last_look_post *post, int32_t local_day) {
    if (local_day < 0 || local_day > POSTING_ZONE_LAST_DAY) return false;
    if (book->channels[post->channel - 1u].weekday_order[posting_zone_weekday(local_day)] > post->order) return true;
    for (uint32_t index = 0; index < POSTING_LAST_LOOK_DATES; index++) {
        const posting_last_look_date *date = &book->dates[index];
        if (date->is_used != 0 && date->local_day == local_day && date->order > post->order) return true;
    }
    return false;
}

posting_stay posting_last_look_why(const posting_last_look_book *book, const posting_last_look_post *post, int64_t now_utc) {
    const posting_last_look_channel *row;
    if (!channel_fits(post->channel)) return POSTING_STAY_NOT;
    row = &book->channels[post->channel - 1u];
    if (row->is_switched_off != 0 || row->is_disabled != 0) return POSTING_STAY_OFF;
    if (post->due_utc <= 0 || now_utc <= 0) return POSTING_STAY_NOT;
    if (posting_missed_is_late(post->due_utc, now_utc, book->missed_limit_s)) return POSTING_STAY_LATE;
    return turned_quiet(book, post, post->due_day) || turned_quiet(book, post, post->today) ? POSTING_STAY_QUIET : POSTING_STAY_NOT;
}
