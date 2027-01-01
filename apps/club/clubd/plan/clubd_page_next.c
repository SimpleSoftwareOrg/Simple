#include "apps/club/clubd/plan/clubd_page_next.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/plan/clubd_page_plan_desk.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/sold/face_sold.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

typedef struct next_work {
    const clubd_page_next_ask *asked;
    pageblocks_plan *plan;
    clubd_page_next_room *room;
} next_work;

typedef struct next_reads {
    const root_page_ports *ports;
} next_reads;

static bool next_is(const pageaddress *address, const char *name) {
    return core_str_eq(core_str_from_cstr(address->row->name), core_str_from_cstr(name));
}

static void next_put(const next_work *work, const char *page, int32_t day) {
    clubd_plan_desk *desk = work->asked->desk;
    const pageaddress_row *row = clubd_plan_row_in(desk, page);
    pageblocks_plan *plan = work->plan;
    char date[WORDS_DATE_BYTES];
    core_buf_t text;
    if (row == NULL || plan->next_count == PAGEBLOCKS_NEXT || !clubd_page_is_night(row)) return;
    if (!clubd_plan_leads_in(desk, work->asked->asking, row)) return;
    pageaddress address = {.row = row, .path_count = 1};
    address.path[0] = (core_str_t){date, words_date_text(day, date, sizeof date)};
    if (!core_buf_init(&text, work->room->text[plan->next_count], CLUBD_PAGE_NEXT_BYTES)) return;
    if (!pageaddress_write(desk->rules->addresses, desk->rules->address_count, &address, &text)) return;
    plan->next[plan->next_count] = core_buf_str(&text);
    plan->next_count++;
}

static const void *next_state(void *context, const char *name, size_t bytes) {
    const next_reads *reads = context;
    return clubd_page_state(reads->ports, name, bytes);
}

static void next_money(const next_work *work, int32_t day) {
    next_reads reads = {.ports = work->asked->ports};
    const face_sold_ask sold = {.context = &reads, .state = next_state, .night = day};
    const bool costs = clubd_page_costs(work->asked->desk, reads.ports);
    const bool known = face_sold_known(&sold);
    if (costs || known) next_put(work, "money_night", day);
    if (costs && known) next_put(work, "sold_night", day);
}

static void next_of_list(const next_work *work, int32_t today) {
    const clubd_page_night_ask *night = &work->asked->night;
    calendar_view_night_page around;
    const calendar_view_night_read read = {.calendar = night->calendar, .scratch = night->scratch, .now_utc = night->now_utc, .night = today};
    if (night->calendar == NULL || !calendar_view_night_around_page(&read, &around)) return;
    if (around.count > 0 || around.later_found) next_put(work, "night", around.count > 0 ? today : around.later);
    if (!around.earlier_found) return;
    next_put(work, "night", around.earlier);
    next_money(work, around.earlier);
}

void clubd_page_next(const clubd_page_next_ask *asked, pageblocks_plan *plan, clubd_page_next_room *room) {
    const next_work work = {.asked = asked, .plan = plan, .room = room};
    const int32_t today = words_shown_day(asked->night.now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    int32_t day = 0;
    plan->next_count = 0;
    if (asked->address->named_count > 0) return;
    if (next_is(asked->address, "tonight") || next_is(asked->address, "nights")) next_of_list(&work, today);
    if (!next_is(asked->address, "night") || asked->address->path_count != 1) return;
    if (eutime_day_from_text(asked->address->path[0], &day) && day <= today) next_money(&work, day);
}
