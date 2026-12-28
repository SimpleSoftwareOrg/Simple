#include "apps/club/face/lead/src/lead_internal.h"

#include <string.h>

enum {
    LEAD_WAIT_LIMIT_S = 86400,
    LEAD_HOUR_S = 3600,
    LEAD_MINUTE_S = 60,
    LEAD_TAIL_BYTES = 192
};

typedef struct lead_when_scratch {
    char day_buf[LEAD_DAY_BYTES];
    char from_buf[LEAD_TIME_BYTES];
    char until_buf[LEAD_TIME_BYTES];
    char tail_buf[LEAD_TAIL_BYTES];
} lead_when_scratch;

static bool lead_when_text_nonempty(core_str_t source, char storage[LEAD_DAY_BYTES]) {
    return lead_clean_into(source, storage, LEAD_DAY_BYTES).len > 0;
}

bool lead_next_ready(const lead_next *next) {
    char storage[LEAD_DAY_BYTES];
    if (!next->has_full) return false;
    return lead_when_text_nonempty(next->name, storage) && lead_when_text_nonempty(next->full_day, storage);
}

static void lead_when_hours(core_buf_t *target, core_str_t from, core_str_t until) {
    if (from.len > 0 && until.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(", "));
        core_buf_put_str(target, from);
        core_buf_put_str(target, core_str_from_cstr(" to "));
        core_buf_put_str(target, until);
    } else if (from.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(", "));
        core_buf_put_str(target, from);
    } else if (until.len > 0) {
        core_buf_put_str(target, core_str_from_cstr(", until "));
        core_buf_put_str(target, until);
    }
}

static void lead_when_earlier(core_buf_t *target, core_str_t day, core_str_t from) {
    if (day.len == 0 && from.len == 0) {
        core_buf_put_str(target, core_str_from_cstr("Open"));
        return;
    }
    core_buf_put_str(target, core_str_from_cstr("Since "));
    if (day.len > 0) core_buf_put_str(target, day);
    if (day.len > 0 && from.len > 0) core_buf_put_str(target, core_str_from_cstr(", "));
    if (from.len > 0) core_buf_put_str(target, from);
}

static void lead_when_event(core_buf_t *target, const lead_event *event, lead_when_scratch *scratch) {
    core_str_t day = lead_clean_into(event->day_words, scratch->day_buf, sizeof scratch->day_buf);
    core_str_t from = lead_clean_into(event->from, scratch->from_buf, sizeof scratch->from_buf);
    core_str_t until = lead_clean_into(event->until, scratch->until_buf, sizeof scratch->until_buf);
    if (event->is_running && event->is_earlier) {
        lead_when_earlier(target, day, from);
        return;
    }
    core_buf_put_str(target, day.len > 0 ? day : core_str_from_cstr("Tonight"));
    lead_when_hours(target, from, until);
}

static core_str_t lead_when_next_tail(const lead_next *next, lead_when_scratch *scratch) {
    core_buf_t out;
    core_str_t day = lead_clean_into(next->full_day, scratch->day_buf, sizeof scratch->day_buf);
    core_str_t from = lead_clean_into(next->from, scratch->from_buf, sizeof scratch->from_buf);
    core_str_t until = lead_clean_into(next->until, scratch->until_buf, sizeof scratch->until_buf);
    if (day.len == 0 || !core_buf_init(&out, scratch->tail_buf, sizeof scratch->tail_buf)) return (core_str_t){NULL, 0};
    core_buf_put_str(&out, core_str_from_cstr(" Next: "));
    core_buf_put_str(&out, day);
    lead_when_hours(&out, from, until);
    return core_buf_str(&out);
}

static void lead_when_cancelled(core_buf_t *target, core_str_t name, size_t tail_len) {
    core_str_t suffix = core_str_from_cstr(" is cancelled.");
    size_t reserve = suffix.len + tail_len + 1u;
    size_t budget = LEAD_LINE_BYTES > reserve ? LEAD_LINE_BYTES - reserve : 0u;
    if (budget > LEAD_NAME_BYTES - 1u) budget = LEAD_NAME_BYTES - 1u;
    lead_put_clean(target, name, budget);
    if (core_buf_len(target) == 0) {
        core_buf_put_str(target, core_str_from_cstr("No event tonight."));
        return;
    }
    core_buf_put_str(target, suffix);
}

static void lead_when_empty(core_buf_t *target, const lead_facts *facts, lead_when_scratch *scratch) {
    bool ready = facts->next.has_full && lead_when_text_nonempty(facts->next.name, scratch->day_buf);
    core_str_t tail = ready ? lead_when_next_tail(&facts->next, scratch) : (core_str_t){NULL, 0};
    if (facts->over > 0) {
        const char *said = facts->over == 1u ? "The event of tonight is over." : "The events of tonight are over.";
        core_buf_put_str(target, core_str_from_cstr(said));
    } else if (tail.len > 0 && facts->cancelled_name.len > 0) {
        lead_when_cancelled(target, facts->cancelled_name, tail.len);
    } else {
        core_buf_put_str(target, core_str_from_cstr("No event tonight."));
    }
    if (tail.len > 0) core_buf_put_str(target, tail);
}

core_str_t lead_put_when(const lead_facts *facts, char room[LEAD_LINE_BYTES]) {
    core_buf_t target;
    lead_when_scratch scratch;
    if (!lead_prepare(facts, room, &target)) return (core_str_t){NULL, 0};
    if (!facts->events_known) {
        core_buf_put_str(&target, core_str_from_cstr("The events of tonight could not be read just now."));
    } else if (lead_has_event(&facts->event)) {
        lead_when_event(&target, &facts->event, &scratch);
    } else {
        lead_when_empty(&target, facts, &scratch);
    }
    return lead_finish(&target);
}

static void lead_opens_hours_mins(core_buf_t *target, uint64_t hours, uint64_t minutes) {
    core_buf_put_str(target, core_str_from_cstr("Opens in "));
    if (hours > 0) {
        core_buf_put_u64(target, hours);
        core_buf_put_str(target, core_str_from_cstr(" h"));
    }
    if (hours > 0 && minutes > 0) core_buf_put_char(target, ' ');
    if (minutes > 0) {
        core_buf_put_u64(target, minutes);
        core_buf_put_str(target, core_str_from_cstr(" min"));
    }
}

static void lead_opens_countdown(core_buf_t *target, uint64_t diff_seconds) {
    uint64_t minutes_all = 0;
    if (diff_seconds >= LEAD_WAIT_LIMIT_S) return;
    if (diff_seconds < LEAD_MINUTE_S) {
        core_buf_put_str(target, core_str_from_cstr("Opens now"));
        return;
    }
    minutes_all = diff_seconds / LEAD_MINUTE_S;
    lead_opens_hours_mins(target, minutes_all / LEAD_MINUTE_S, minutes_all % LEAD_MINUTE_S);
}

static void lead_opens_running(core_buf_t *target, core_str_t until) {
    if (until.len > 0) {
        core_buf_put_str(target, core_str_from_cstr("Open until "));
        core_buf_put_str(target, until);
        return;
    }
    core_buf_put_str(target, core_str_from_cstr("Opens now"));
}

static void lead_opens_next(core_buf_t *target, const lead_next *next) {
    if (!lead_next_ready(next) || !next->has_days || next->in_days < 0) return;
    if (next->in_days == 0) {
        core_buf_put_str(target, core_str_from_cstr("Today"));
    } else if (next->in_days == 1) {
        core_buf_put_str(target, core_str_from_cstr("Tomorrow"));
    } else {
        core_buf_put_str(target, core_str_from_cstr("In "));
        core_buf_put_u64(target, (uint64_t)next->in_days);
        core_buf_put_str(target, core_str_from_cstr(" days"));
    }
}

static void lead_opens_event(core_buf_t *target, const lead_facts *facts) {
    char until_buf[LEAD_TIME_BYTES];
    const lead_event *event = &facts->event;
    if (event->is_running || (event->has_clock && event->now_utc >= event->start_utc)) {
        lead_opens_running(target, lead_clean_into(event->until, until_buf, sizeof until_buf));
    } else if (event->has_clock) {
        lead_opens_countdown(target, (uint64_t)event->start_utc - (uint64_t)event->now_utc);
    }
    if (facts->more > 0 && core_buf_len(target) > 0) core_buf_put_char(target, '.');
    lead_write_more(target, facts->more);
}

core_str_t lead_put_opens(const lead_facts *facts, char room[LEAD_LINE_BYTES]) {
    core_buf_t target;
    if (!lead_prepare(facts, room, &target) || !facts->events_known) return (core_str_t){NULL, 0};
    if (lead_has_event(&facts->event)) {
        lead_opens_event(&target, facts);
    } else {
        lead_opens_next(&target, &facts->next);
    }
    return lead_finish(&target);
}
