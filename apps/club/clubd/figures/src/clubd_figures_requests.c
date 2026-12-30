#include <string.h>

#include "apps/club/clubd/figures/src/clubd_figures_internal.h"
#include "lib/base/core/narrow.h"

enum { FIGURES_HALF = 50, FIGURES_MOST = 95 };

static core_str_t name_of(const timesums_name *name) { return (core_str_t){name->text, name->text_bytes}; }

static bool is_asked(const timesums_name *name, core_str_t own_page) {
    if (!name->used || !timesums_is_asked(name->kind)) return false;
    return name->kind != TIMEROW_PAGE || !core_str_eq(name_of(name), own_page);
}

static void add_name(clubd_figures *held, const timesums_day *day, uint32_t place) {
    const timesums_total *total = &day->totals[place];
    held->all.count += total->count;
    held->all.failed += total->failed;
    held->all.left += total->left;
    if (total->worst_us > held->all.worst_us) held->all.worst_us = total->worst_us;
    held->all.wait_us += total->wait_us;
    held->all.own_us += total->own_us;
    held->all.sync_us += total->sync_us;
    held->all.outside_us += total->outside_us;
    held->all.still_us += total->still_us;
    held->all.send_us += total->send_us;
    for (uint32_t index = 0; index < TIMESUMS_CLASSES; index++) held->classes[index] += day->classes[place][index];
}

static void add_by_itself(clubd_figures *held, const clubd_figures_ask *ask, const timesums_day *day) {
    for (uint32_t place = 0; place < TIMESUMS_NAMES; place++) {
        if (!ask->sums->names[place].used || ask->sums->names[place].kind != TIMEROW_MEASUREMENT) continue;
        held->facts.by_itself += day->totals[place].count;
        held->facts.by_itself_failed += day->totals[place].failed;
    }
}

static void add_day(clubd_figures *held, const clubd_figures_ask *ask, const timesums_day *day) {
    held->all = (timesums_total){0};
    memset(held->classes, 0, sizeof held->classes);
    for (uint32_t place = 0; place < TIMESUMS_NAMES; place++) {
        if (day->totals[place].count > 0 && is_asked(&ask->sums->names[place], ask->own_page)) add_name(held, day, place);
    }
}

static int64_t length_of(const clubd_figures *held, uint32_t of_hundred) {
    const uint64_t wanted = ((uint64_t)held->all.count * of_hundred + FIGURES_HUNDRED - 1u) / FIGURES_HUNDRED;
    uint64_t passed = 0;
    if (wanted == 0) return SYSTEM_CARD_NOT_KNOWN;
    for (uint32_t index = 0; index < TIMESUMS_CLASSES; index++) {
        passed += held->classes[index];
        if (passed >= wanted) return core_at_most_u32(timesums_border(index), held->all.worst_us);
    }
    return held->all.worst_us;
}

static bool is_first(const clubd_figures_ask *ask, int64_t day, int64_t today) {
    if (day <= today - SYSTEM_CARD_DAYS) return false;
    for (int64_t before = day - 1; before >= today - SYSTEM_CARD_DAYS; before--) {
        if (!clubd_figures_read(ask, before) || timesums_day_of(ask->sums, before) != NULL) return false;
    }
    return true;
}

static void take_day(clubd_figures *held, const clubd_figures_ask *ask, system_card_day *told, int64_t today) {
    const timesums_day *day = clubd_figures_read(ask, told->day) ? timesums_day_of(ask->sums, told->day) : NULL;
    if (day == NULL) return;
    add_day(held, ask, day);
    told->count = held->all.count;
    told->most_us = length_of(held, FIGURES_MOST);
    told->whole = !is_first(ask, told->day, today);
}

void clubd_figures_requests(clubd_figures *held, const clubd_figures_ask *ask, int64_t today) {
    const timesums_day *day = held->facts.sums_known ? timesums_day_of(ask->sums, today) : NULL;
    for (uint32_t index = 0; index < SYSTEM_CARD_DAYS; index++) take_day(held, ask, &held->facts.days[index], today);
    if (day == NULL) return;
    add_day(held, ask, day);
    held->facts.count = held->all.count;
    held->facts.failed = held->all.failed;
    held->facts.left = held->all.left;
    add_by_itself(held, ask, day);
    held->facts.typical_us = length_of(held, FIGURES_HALF);
    held->facts.most_us = length_of(held, FIGURES_MOST);
    clubd_figures_shares(held);
    clubd_figures_slowest(held, ask, day);
}

static bool stands_before(const clubd_figures *held, uint32_t place, uint32_t worst_us) {
    return place >= held->facts.slowest_count || worst_us > held->facts.slowest[place].worst_us;
}

static void keep_slow(clubd_figures *held, const timesums_name *name, const timesums_total *total) {
    system_card_slow *rows = held->facts.slowest;
    uint32_t place = 0;
    while (place < SYSTEM_CARD_SLOWEST && !stands_before(held, place, total->worst_us)) place++;
    if (place == SYSTEM_CARD_SLOWEST) return;
    if (held->facts.slowest_count < SYSTEM_CARD_SLOWEST) held->facts.slowest_count++;
    for (uint32_t behind = held->facts.slowest_count - 1u; behind > place; behind--) rows[behind] = rows[behind - 1u];
    rows[place] = (system_card_slow){.name = name_of(name), .count = total->count, .worst_us = total->worst_us, .kind = name->kind};
}

void clubd_figures_slowest(clubd_figures *held, const clubd_figures_ask *ask, const timesums_day *day) {
    for (uint32_t place = 0; place < TIMESUMS_NAMES; place++) {
        const timesums_name *name = &ask->sums->names[place];
        if (day->totals[place].count > 0 && is_asked(name, ask->own_page)) keep_slow(held, name, &day->totals[place]);
    }
    for (uint32_t place = 0; ask->title != NULL && place < held->facts.slowest_count; place++) {
        core_buf_t title;
        CORE_BUF_START(&title, held->titles[place]);
        ask->title(ask->title_context, held->facts.slowest[place].kind, held->facts.slowest[place].name, &title);
        if (!core_buf_overflow(&title)) held->facts.slowest[place].title = core_buf_str(&title);
    }
}
