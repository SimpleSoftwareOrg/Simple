#include <string.h>

#include "systems/posting/editorial/switch_source/src/switch_source_internal.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

static int32_t switch_source_local_day(const posting_content_state *content, int64_t utc) {
    const int64_t last_utc = (int64_t)POSTING_ZONE_LAST_DAY * POSTING_ZONE_SECONDS_PER_DAY;
    posting_zone_setting zone = {0};
    post_local_date local;
    int32_t day;
    if (utc < 0 || utc > last_utc) return -1;
    if (content->has_zone != 0u) memcpy(&zone, &content->zone, sizeof zone);
    if (!posting_zone_local_date(&zone, utc, &local)) return -1;
    day = posting_zone_day_from_civil(local.year, local.month, local.day);
    if (day < 0 || day > POSTING_ZONE_LAST_DAY) return -1;
    return day;
}

static bool switch_source_day_turned_quiet(const posting_last_look_book *book, uint8_t channel,
                                           int32_t local_day, uint64_t order) {
    const posting_last_look_channel *row;
    uint32_t weekday;
    if (local_day < 0 || local_day > POSTING_ZONE_LAST_DAY) return false;
    row = &book->channels[channel - 1u];
    weekday = posting_zone_weekday(local_day);
    if (row->weekday_order[weekday] > order) return true;
    for (uint32_t index = 0u; index < POSTING_LAST_LOOK_DATES; index++) {
        const posting_last_look_date *date = &book->dates[index];
        if (date->is_used != 0u && date->local_day == local_day && date->order > order) return true;
    }
    return false;
}

bool switch_source_is_quiet(const switch_source_thing *thing) {
    const posting_content_state *content = thing->source->goes->content;
    const int64_t now_utc = thing->source->goes->held.now_utc;
    int32_t due_day;
    int32_t today;
    if (thing->due_utc <= 0 || now_utc <= 0) return false;
    due_day = switch_source_local_day(content, thing->due_utc);
    today = switch_source_local_day(content, now_utc);
    return switch_source_day_turned_quiet(&content->last_look, thing->source->channel, due_day, thing->order) ||
           switch_source_day_turned_quiet(&content->last_look, thing->source->channel, today, thing->order);
}
