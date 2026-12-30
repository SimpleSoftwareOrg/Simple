#include "tools/fill/fill.h"

#include <stdbool.h>
#include <string.h>

enum { HUNDRED = 100 };

typedef struct fill_totals {
    uint32_t tables;
    uint32_t over;
} fill_totals;

static const fill_list *const lists[] = {&fill_venue, &fill_money, &fill_trade, &fill_posting, &fill_house,
                                       &fill_others};

static bool place_used(const unsigned char *place, uint32_t bytes) {
    for (uint32_t index = 0; index < bytes; index++) {
        if (place[index] != 0) return true;
    }
    return false;
}

uint32_t fill_places(const fill_table *table) {
    return table->kind == FILL_PLACES ? table->room / table->entry_bytes : table->room;
}

uint32_t fill_used(const fill_table *table, const void *state) {
    const unsigned char *bytes = (const unsigned char *)state + table->start;
    uint32_t used = 0;
    if (table->kind == FILL_COUNTED) return table->count(state);
    if (table->kind != FILL_PLACES) {
        memcpy(&used, bytes, sizeof used);
        return used;
    }
    for (uint32_t place = 0; place < fill_places(table); place++) {
        used += place_used(bytes + (size_t)place * table->entry_bytes, table->entry_bytes) ? 1u : 0u;
    }
    return used;
}

uint32_t fill_percent(const fill_table *table, uint32_t used) {
    uint32_t places = fill_places(table);
    if (places == 0) return 0;
    return (uint32_t)((uint64_t)used * HUNDRED / places);
}

static void put_places(core_buf_t *text, const fill_table *table, uint32_t used) {
    uint32_t percent = fill_percent(table, used);
    clubd_put_word(text, percent >= FILL_OVER_PERCENT ? "OVER " : "fill ");
    core_buf_put_u64(text, percent);
    clubd_put_word(text, "% used=");
    core_buf_put_u64(text, used);
    clubd_put_word(text, " of=");
    core_buf_put_u64(text, fill_places(table));
}

static bool say_table(clubd_status_sink sink, const fill_table *table, uint32_t used) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    if (table->kind == FILL_LOST) {
        clubd_put_word(&text, "lost ");
        core_buf_put_u64(&text, used);
    } else {
        put_places(&text, table, used);
    }
    core_buf_put_char(&text, ' ');
    clubd_put_word(&text, table->system);
    core_buf_put_char(&text, ' ');
    clubd_put_word(&text, table->state);
    core_buf_put_char(&text, ' ');
    clubd_put_word(&text, table->table);
    return clubd_say_text(sink, &text);
}

static uint16_t system_named(const evplan *plan, const char *name) {
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        if (strcmp(plan->application->systems[system]->name, name) == 0) return system;
    }
    return EVPLAN_NONE;
}

static const void *state_of(const evplan *plan, const fill_table *table) {
    uint16_t system = system_named(plan, table->system);
    uint16_t selector = system == EVPLAN_NONE ? EVPLAN_NONE : evplan_selector_named(plan, system, table->state);
    uint32_t bytes = 0;
    const void *state = selector == EVPLAN_NONE ? NULL : evplan_state(plan, system, selector, &bytes);
    return bytes == table->state_bytes ? state : NULL;
}

static void say_missing(clubd_status_sink sink, const fill_table *table) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    CORE_BUF_START(&text, room);
    clubd_put_word(&text, table->state);
    clubd_say_error(sink, &text);
}

static bool say_list(const evplan *plan, clubd_status_sink sink, const fill_list *list, fill_totals *totals) {
    for (size_t index = 0; index < list->count; index++) {
        const fill_table *table = &list->tables[index];
        const void *state = state_of(plan, table);
        uint32_t used = 0;
        if (state == NULL) {
            say_missing(sink, table);
            return false;
        }
        used = fill_used(table, state);
        if (!say_table(sink, table, used)) return false;
        totals->tables++;
        totals->over += fill_percent(table, used) >= FILL_OVER_PERCENT ? 1u : 0u;
    }
    return true;
}

static bool say_totals(clubd_status_sink sink, const fill_totals *totals) {
    char room[CLUBD_STATUS_LINE_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, room, sizeof room)) return false;
    clubd_put_word(&text, "tables total=");
    core_buf_put_u64(&text, totals->tables);
    clubd_put_word(&text, " over=");
    core_buf_put_u64(&text, totals->over);
    return clubd_say_text(sink, &text);
}

int32_t fill_say(const evplan *plan, clubd_status_sink sink) {
    fill_totals totals = {0};
    if (plan == NULL || sink.line == NULL) return FILL_FAILED;
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        if (!say_list(plan, sink, lists[index], &totals)) return FILL_FAILED;
    }
    if (!say_totals(sink, &totals)) return FILL_FAILED;
    return totals.over == 0 ? FILL_OK : FILL_OVER;
}

int32_t fill_print(ports_kfs_t files, clubd_status_sink sink, evreplay_report *report) {
    const evreplay *replay;
    if (sink.line == NULL || report == NULL || files.ops == NULL) return FILL_FAILED;
    replay = clubd_replay_run(files, report);
    if (replay == NULL) return clubd_say_failed(sink, "clubd fill: cannot read the event file: replay result ", (uint64_t)report->result);
    if (report->skipped != 0) {
        clubd_say_newer(sink, "clubd fill", report);
        return FILL_FAILED;
    }
    if (report->torn_bytes != 0) return clubd_say_failed(sink, "clubd fill: the event file has a torn end, bytes: ", report->torn_bytes);
    return fill_say(&replay->plan, sink);
}
