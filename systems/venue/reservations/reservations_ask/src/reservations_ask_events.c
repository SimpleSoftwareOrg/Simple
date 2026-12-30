#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

enum { RESERVATIONS_ASK_DATE_LINE = 96 };

static bool reservations_ask_known(const venue_calendar_entry *entry) {
    return entry != NULL && entry->core.brand != 0u;
}

static void reservations_ask_put_day(core_buf_t *line, int32_t night) {
    char shown[EUTIME_DAY_TEXT_BYTES];
    size_t written = eutime_day_to_text(night, shown, sizeof shown);
    core_buf_put(line, shown, written);
}

static void reservations_ask_night_refused(const reservations_ask_run *run, int32_t night, size_t count) {
    char storage[RESERVATIONS_ASK_DATE_LINE];
    core_buf_t line;
    CORE_BUF_START(&line, storage);
    core_buf_put_str(&line, core_str_from_cstr(count == 0u ? "date: no event on " : "date: "));
    reservations_ask_put_day(&line, night);
    if (count > 0u) {
        core_buf_put_str(&line, core_str_from_cstr(" has "));
        core_buf_put_u64(&line, count);
        core_buf_put_str(&line, core_str_from_cstr(" events; give event_id"));
    }
    args_fail(run->reader, core_buf_cstr(&line));
}

void reservations_ask_event_of(const reservations_ask_run *run, reservations_ask_target *target) {
    const venue_calendar_entry *found = NULL;
    size_t count = 0;
    if (target->target == RESERVATIONS_TARGET_EVENT) {
        if (!reservations_ask_known(venue_calendar_event(run->calendar, target->event))) {
            args_fail(run->reader, "event_id: no event with this id");
        }
        return;
    }
    for (const venue_calendar_entry *next = venue_calendar_night_next(run->calendar, target->night, NULL); next != NULL;
         next = venue_calendar_night_next(run->calendar, target->night, next)) {
        found = next;
        count++;
    }
    if (count != 1u) {
        reservations_ask_night_refused(run, target->night, count);
        return;
    }
    memcpy(target->event, found->core.event_id, RESERVATIONS_ID_BYTES);
}

static uint64_t reservations_ask_count_event(const reservations_ask_run *run, const uint8_t *event,
                                             bool with_cancelled) {
    resv_filter filter = {.with_cancelled = with_cancelled};
    memcpy(filter.event, event, RESERVATIONS_ID_BYTES);
    return resv_list_event(run->book, &filter, NULL, 0);
}

uint64_t reservations_ask_matching(const reservations_ask_run *run, const reservations_ask_target *target,
                                   bool with_cancelled) {
    uint64_t total = 0;
    if (target->target == RESERVATIONS_TARGET_EVENT) return reservations_ask_count_event(run, target->event, with_cancelled);
    for (const venue_calendar_entry *next = venue_calendar_night_next(run->calendar, target->night, NULL); next != NULL;
         next = venue_calendar_night_next(run->calendar, target->night, next)) {
        total += reservations_ask_count_event(run, next->core.event_id, with_cancelled);
    }
    return total;
}
