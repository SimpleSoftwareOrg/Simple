#include "systems/posting/editorial/week_text/src/week_text_internal.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/text_signs/text_signs.h"

enum {
    WEEK_TEXT_HOUR_MAX = 23,
    WEEK_TEXT_MINUTE_MAX = 59,
    WEEK_TEXT_MONTH_MAX = 12,
    WEEK_TEXT_DAY_MAX = 31,
    WEEK_TEXT_EPOCH_WEEKDAY = 3,
    WEEK_TEXT_UTF8_CHUNK = 4,
    WEEK_TEXT_TEN = 10
};

bool week_text_day_of(const post_local_date *date, int32_t *day_out) {
    if (date->year < POST_YEAR_MIN || date->year > POST_YEAR_MAX) {
        return false;
    }
    if (date->month < 1u || date->month > WEEK_TEXT_MONTH_MAX || date->day < 1u || date->day > WEEK_TEXT_DAY_MAX) {
        return false;
    }
    return eutime_day_of_date((eutime_date){.year = date->year, .month = date->month, .day = date->day}, day_out);
}

int32_t week_text_known_day(const post_local_date *date) {
    int32_t cal_day = 0;
    return week_text_day_of(date, &cal_day) ? cal_day : 0;
}

int32_t week_text_night_of(const post_local_date *start) {
    const int32_t cal_day = week_text_known_day(start);
    return start->hour < WEEK_TEXT_NIGHT_END_HOUR ? cal_day - 1 : cal_day;
}

bool week_text_day_parts(int32_t day_num, week_text_day *parts) {
    static const uint8_t weekdays[WEEK_TEXT_DAYS] = {0u, 1u, 2u, 3u, 4u, 5u, 6u};
    const eutime_date date = eutime_date_of_day(day_num);
    int32_t weekday_num;
    if (day_num < 0 || date.year > POST_YEAR_MAX) {
        return false;
    }
    weekday_num = (day_num + WEEK_TEXT_EPOCH_WEEKDAY) % WEEK_TEXT_DAYS;
    if (weekday_num < 0 || weekday_num >= WEEK_TEXT_DAYS) {
        return false;
    }
    if (date.month < 1 || date.month > WEEK_TEXT_MONTH_MAX || date.day < 1 || date.day > WEEK_TEXT_DAY_MAX) {
        return false;
    }
    parts->month = core_at_most_u8((uint64_t)date.month, WEEK_TEXT_MONTH_MAX);
    parts->day = core_at_most_u8((uint64_t)date.day, WEEK_TEXT_DAY_MAX);
    parts->weekday = weekdays[weekday_num];
    parts->reserved = 0u;
    return true;
}

static bool week_text_valid_utf8_line(core_str_t text) {
    unsigned char chunk[WEEK_TEXT_UTF8_CHUNK];
    size_t offset = 0u;
    while (offset < text.len) {
        size_t avail = text.len - offset;
        size_t take = avail > sizeof chunk ? sizeof chunk : avail;
        size_t width;
        memcpy(chunk, text.ptr + offset, take);
        width = json_utf8_seq_len(chunk, take);
        if (width == 0u || width > avail || chunk[0] == '\n' || chunk[0] == '\r') {
            return false;
        }
        offset += width;
    }
    return true;
}

static bool week_text_has_unseen(core_str_t text) {
    text_signs_found found = text_signs_look(text);
    return found.tabs != 0u || found.breaks != 0u || found.refused != 0u;
}

static week_text_outcome week_text_check_line(core_str_t text, bool allow_empty, size_t max_bytes) {
    if (text.ptr == NULL && text.len > 0u) {
        return WEEK_TEXT_BAD_ARG;
    }
    if (text.len == 0u) {
        return allow_empty ? WEEK_TEXT_OK : WEEK_TEXT_NO_TITLE;
    }
    if (max_bytes > 0u && text.len > max_bytes) {
        return WEEK_TEXT_LINE_TOO_LONG;
    }
    if (!week_text_valid_utf8_line(text) || week_text_has_unseen(text)) {
        return WEEK_TEXT_BAD_TEXT;
    }
    return WEEK_TEXT_OK;
}

static bool week_text_has_duplicate_id(const week_text_event *events, size_t count) {
    size_t left;
    size_t right;
    for (left = 0u; left < count; left++) {
        for (right = left + 1u; right < count; right++) {
            if (memcmp(events[left].event_id, events[right].event_id, EDITORIAL_ID_BYTES) == 0) {
                return true;
            }
        }
    }
    return false;
}

static week_text_outcome week_text_accept_event(const week_text_event *event, uint8_t index, week_text_plan *plan) {
    week_text_outcome status = week_text_check_line(event->title, false, 0u);
    status = status == WEEK_TEXT_OK ? week_text_check_line(event->link, true, 0u) : status;
    if (status != WEEK_TEXT_OK) {
        return status;
    }
    plan->items[plan->count] = index;
    plan->count += 1u;
    plan->has_links = event->link.len > 0u ? 1u : plan->has_links;
    return WEEK_TEXT_OK;
}

static week_text_outcome week_text_take_event(const week_text_event *event, uint8_t index, week_text_plan *plan) {
    int32_t cal_day = 0;
    int32_t night_day;
    if (event->start.hour > WEEK_TEXT_HOUR_MAX || event->start.minute > WEEK_TEXT_MINUTE_MAX ||
        !week_text_day_of(&event->start, &cal_day)) {
        return WEEK_TEXT_BAD_DATE;
    }
    night_day = event->start.hour < WEEK_TEXT_NIGHT_END_HOUR ? cal_day - 1 : cal_day;
    if (night_day < plan->week_start || night_day >= plan->week_start + WEEK_TEXT_DAYS) {
        return WEEK_TEXT_OK;
    }
    if (event->is_cancelled != 0u) {
        plan->cancelled += 1u;
        return WEEK_TEXT_OK;
    }
    return week_text_accept_event(event, index, plan);
}

static week_text_outcome week_text_check_head(const week_text_ask *ask, week_text_plan *plan) {
    week_text_outcome status;
    if (ask->language != POST_LANG_EN && ask->language != POST_LANG_BG) {
        return WEEK_TEXT_BAD_LANGUAGE;
    }
    if (ask->event_count > WEEK_TEXT_EVENTS_MAX) {
        return WEEK_TEXT_TOO_MANY_EVENTS;
    }
    if ((ask->event_count > 0u && ask->events == NULL) || !week_text_day_of(&ask->first_day, &plan->week_start)) {
        return ask->event_count > 0u && ask->events == NULL ? WEEK_TEXT_BAD_ARG : WEEK_TEXT_BAD_DATE;
    }
    status = week_text_check_line(ask->opening, true, WEEK_TEXT_LINE_MAX);
    return status == WEEK_TEXT_OK ? week_text_check_line(ask->closing, true, WEEK_TEXT_LINE_MAX) : status;
}

week_text_outcome week_text_collect(const week_text_ask *ask, week_text_plan *plan) {
    uint8_t index;
    week_text_outcome status = week_text_check_head(ask, plan);
    if (status != WEEK_TEXT_OK) {
        return status;
    }
    if (week_text_has_duplicate_id(ask->events, ask->event_count)) {
        return WEEK_TEXT_DUPLICATE_ID;
    }
    for (index = 0u; index < ask->event_count; index++) {
        status = week_text_take_event(&ask->events[index], index, plan);
        if (status != WEEK_TEXT_OK) {
            return status;
        }
    }
    return plan->count == 0u ? WEEK_TEXT_EMPTY : WEEK_TEXT_OK;
}

static int week_text_compare_title(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared > 0u ? memcmp(left.ptr, right.ptr, shared) : 0;
    if (order != 0) {
        return order;
    }
    return left.len < right.len ? -1 : (left.len > right.len ? 1 : 0);
}

static bool week_text_comes_before(const week_text_event *left, const week_text_event *right) {
    const int32_t left_day = week_text_known_day(&left->start);
    const int32_t right_day = week_text_known_day(&right->start);
    int order;
    if (left_day != right_day) {
        return left_day < right_day;
    }
    if (left->start.hour != right->start.hour || left->start.minute != right->start.minute) {
        return left->start.hour != right->start.hour ? left->start.hour < right->start.hour
                                                     : left->start.minute < right->start.minute;
    }
    order = week_text_compare_title(left->title, right->title);
    if (order != 0) {
        return order < 0;
    }
    return memcmp(left->event_id, right->event_id, EDITORIAL_ID_BYTES) < 0;
}

void week_text_sort(const week_text_event *events, uint8_t *items, uint32_t count) {
    uint32_t index;
    for (index = 1u; index < count; index++) {
        uint8_t held = items[index];
        uint32_t place = index;
        while (place > 0u && week_text_comes_before(&events[held], &events[items[place - 1u]])) {
            items[place] = items[place - 1u];
            place -= 1u;
        }
        items[place] = held;
    }
}
