#include "apps/club/clubd/system/clubd_page_system.h"

#include <stddef.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/face_collect_system.h"
#include "systems/front/system/front_table.h"

static const char SYSTEM_PAGE[] = "system";

static void system_put_page(clubd_plan_desk *plan, core_str_t name, core_buf_t *title) {
    char room[PAGESERVE_NAME_BYTES + 1];
    core_buf_t text;
    const pageaddress_row *row;
    CORE_BUF_START(&text, room);
    core_buf_put_str(&text, name);
    row = core_buf_overflow(&text) ? NULL : clubd_plan_row_in(plan, core_buf_cstr(&text));
    if (row != NULL && row->title != NULL) core_buf_put_str(title, core_str_from_cstr(row->title));
}

static void system_put_action(core_str_t action, core_buf_t *title) {
    core_str_t word = {0};
    core_str_t rest = action;
    while (core_str_split_once(rest, core_str_from_cstr("_"), &word, &rest)) {
        core_buf_put_str(title, word);
        core_buf_put_char(title, ' ');
    }
    core_buf_put_str(title, word);
}

static void system_title(void *context, uint8_t kind, core_str_t name, core_buf_t *title) {
    core_str_t family = {0};
    core_str_t action = {0};
    if (kind == TIMEROW_PAGE) system_put_page(context, name, title);
    if (kind == TIMEROW_PAGE || !core_str_split_once(name, core_str_from_cstr("."), &family, &action)) return;
    for (size_t index = 0; index < FRONT_FAMILIES; index++) {
        if (!core_str_eq(family, core_str_from_cstr(front_families[index].name))) continue;
        core_buf_put_str(title, core_str_from_cstr(front_families[index].title));
        core_buf_put_str(title, core_str_from_cstr(", "));
        system_put_action(action, title);
        return;
    }
}

static clubd_figures_ask system_ask(const root_page_ports *ports, const root_page_times *times, int64_t now_utc) {
    return (clubd_figures_ask){.sums = times->sums,
                               .alarms = clubd_page_state(ports, "notify.watch", sizeof(watchbook_state)),
                               .outside = clubd_page_state(ports, "outside.status", sizeof(outside_status_status)),
                               .rooms = times->watch_room,
                               .title = system_title,
                               .own_page = core_str_from_cstr(SYSTEM_PAGE),
                               .now_utc = now_utc,
                               .sums_known = times->known,
                               .days_unread = times->days_unread};
}

void clubd_page_system_told(clubd_page_system *held, const root_page_ports *ports, face_day_ask *ask) {
    if (ports == NULL || !face_shows_system(ask)) return;
    const root_page_times times = ports->times(ports->context);
    ask->system = &held->figures.facts;
    if (held->taken_utc == ask->now_utc && held->requests == times.sums->requests) return;
    clubd_figures_ask figures = system_ask(ports, &times, ask->now_utc);
    figures.title_context = held->plan;
    clubd_figures_take(&held->figures, &figures);
    held->taken_utc = ask->now_utc;
    held->requests = times.sums->requests;
}

enum { SYSTEM_HALF_MILLI = 500, SYSTEM_MICROS_IN_MILLI = 1000 };

enum { SYSTEM_MARK_BITS = 64, SYSTEM_MARK_STEP = 8, SYSTEM_MARK_BYTE = 0xFF };

static const uint64_t system_mark_start = UINT64_C(14695981039346656037);
static const uint64_t system_mark_factor = UINT64_C(1099511628211);

static void system_mark_u64(uint64_t *hash, uint64_t value) {
    for (uint32_t shift = 0; shift < SYSTEM_MARK_BITS; shift += SYSTEM_MARK_STEP) {
        *hash ^= (value >> shift) & SYSTEM_MARK_BYTE;
        *hash *= system_mark_factor;
    }
}

static void system_mark_i64(uint64_t *hash, int64_t value) {
    system_mark_u64(hash, (uint64_t)value);
}

static void system_mark_str(uint64_t *hash, core_str_t text) {
    system_mark_u64(hash, text.len);
    for (size_t index = 0; index < text.len; index++) system_mark_u64(hash, (uint8_t)text.ptr[index]);
}

static int64_t system_mark_millis(int64_t micros) {
    return micros >= 0 ? (micros + SYSTEM_HALF_MILLI) / SYSTEM_MICROS_IN_MILLI : SYSTEM_CARD_NOT_KNOWN;
}

static void system_mark_days(uint64_t *hash, const system_card_facts *facts) {
    for (uint32_t index = 0; index < SYSTEM_CARD_DAYS; index++) {
        const system_card_day *day = &facts->days[index];
        system_mark_i64(hash, day->day);
        system_mark_u64(hash, day->whole ? 1u : 0u);
        if (!day->whole) continue;
        system_mark_i64(hash, day->count);
        system_mark_i64(hash, system_mark_millis(day->most_us));
        if (index > 0u) system_mark_i64(hash, day->grown_bytes);
    }
}

static void system_mark_lists(uint64_t *hash, const system_card_facts *facts) {
    system_mark_u64(hash, facts->slowest_count);
    for (uint32_t index = 0; index < facts->slowest_count && index < SYSTEM_CARD_SLOWEST; index++) {
        system_mark_u64(hash, facts->slowest[index].kind);
        system_mark_str(hash, facts->slowest[index].name);
        system_mark_i64(hash, facts->slowest[index].count);
        system_mark_i64(hash, system_mark_millis(facts->slowest[index].worst_us));
    }
    system_mark_u64(hash, facts->table_count);
    for (uint32_t index = 0; index < facts->table_count && index < SYSTEM_CARD_TABLES; index++) {
        system_mark_str(hash, facts->tables[index].name);
        system_mark_u64(hash, facts->tables[index].used);
        system_mark_u64(hash, facts->tables[index].places);
        system_mark_i64(hash, facts->tables[index].percent);
    }
}

static void system_mark_requests(uint64_t *hash, const system_card_facts *facts) {
    system_mark_u64(hash, facts->sums_known ? 1u : 0u);
    system_mark_i64(hash, facts->count);
    system_mark_i64(hash, facts->failed);
    system_mark_i64(hash, facts->left);
    system_mark_i64(hash, facts->by_itself);
    system_mark_i64(hash, facts->by_itself_failed);
    system_mark_i64(hash, system_mark_millis(facts->typical_us));
    system_mark_i64(hash, system_mark_millis(facts->most_us));
    system_mark_i64(hash, facts->outside_hour_ms);
    system_mark_i64(hash, facts->outside_day_ms);
    system_mark_i64(hash, facts->outside_worst_ms);
    for (uint32_t part = 0; part < SYSTEM_CARD_PARTS; part++) system_mark_i64(hash, facts->parts[part]);
}

static uint64_t system_mark_facts(const system_card_facts *facts) {
    uint64_t hash = system_mark_start;
    system_mark_u64(&hash, 1u);
    system_mark_i64(&hash, facts->since_utc);
    system_mark_i64(&hash, facts->unread_day);
    system_mark_i64(&hash, facts->unread_count);
    system_mark_i64(&hash, facts->away_ms);
    system_mark_i64(&hash, facts->away_most_ms);
    system_mark_i64(&hash, facts->file_bytes);
    system_mark_i64(&hash, facts->grown_bytes);
    system_mark_i64(&hash, facts->counted_utc);
    system_mark_u64(&hash, facts->tables_counted);
    system_mark_requests(&hash, facts);
    system_mark_days(&hash, facts);
    system_mark_lists(&hash, facts);
    return hash;
}

uint64_t clubd_page_system_mark(clubd_page_system *held, const root_page_ports *ports, int64_t now_utc) {
    if (held == NULL || ports == NULL || ports->times == NULL) return 0;
    const root_page_times times = ports->times(ports->context);
    const clubd_figures_ask figures = {.sums = times.sums,
                                       .rooms = times.watch_room,
                                       .own_page = core_str_from_cstr(SYSTEM_PAGE),
                                       .now_utc = now_utc,
                                       .sums_known = times.known && times.sums != NULL,
                                       .days_unread = times.sums == NULL ? 0 : times.days_unread};
    clubd_figures_take(&held->figures, &figures);
    held->taken_utc = now_utc == 0 ? -1 : 0;
    return system_mark_facts(&held->figures.facts);
}
