#include "apps/club/clubd/pagewatch/src/pagewatch_internal.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_plan_desk.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/plan/clubd_page_store.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

root_page_log pagewatch_log(const root_page_ports *ports) {
    if (ports == NULL || ports->log == NULL) return (root_page_log){0};
    return ports->log(ports->context);
}

uint64_t pagewatch_next_seq(const root_page_ports *ports, uint16_t system) {
    return ports->events(ports->context, system);
}

int64_t pagewatch_minute_of(int64_t now_utc) {
    int64_t quotient = now_utc / PAGEWATCH_SECONDS_IN_MINUTE;
    int64_t remainder = now_utc % PAGEWATCH_SECONDS_IN_MINUTE;
    return remainder < 0 ? quotient - 1 : quotient;
}

int32_t pagewatch_club_day_of(int64_t now_utc) {
    return words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

uint64_t pagewatch_next_version(clubd_pagewatch *watch) {
    uint64_t local = watch->version & PAGEWATCH_VERSION_MASK;
    if (local >= PAGEWATCH_VERSION_MASK) {
        watch->unsure = true;
        return watch->version;
    }
    watch->version = (watch->start_epoch << PAGEWATCH_VERSION_SHIFT) | (local + 1u);
    return watch->version;
}

static void pagewatch_reset_stamps(clubd_pagewatch *watch, uint64_t stamp) {
    watch->reset_version = stamp;
    watch->config_version = stamp;
    watch->system_mark_version = stamp;
    watch->store_mark_version = stamp;
    watch->minute_version = stamp;
    watch->day_version = stamp;
    for (uint16_t selector = 0; selector < watch->selector_count; selector++) {
        watch->selector_touched[selector] = stamp;
    }
    for (uint16_t page = 0; page < watch->page_count; page++) {
        watch->page_touched[page] = stamp;
    }
}

void pagewatch_bump_all(clubd_pagewatch *watch) {
    pagewatch_reset_stamps(watch, pagewatch_next_version(watch));
}

uint32_t pagewatch_kind_row(const clubd_pagewatch *watch, uint16_t system, uint16_t kind) {
    uint32_t scope = kind / EV_SCOPE_KINDS;
    uint32_t index = kind % EV_SCOPE_KINDS;
    if (system >= watch->system_count || scope >= EV_SCOPE_COUNT) return UINT32_MAX;
    if (index >= watch->scope_entries[system][scope]) return UINT32_MAX;
    return watch->first_kind[system][scope] + index;
}

static void pagewatch_mark_pages(clubd_pagewatch *watch, const uint64_t dirty[CLUBD_PAGEWATCH_PAGE_WORDS], uint64_t stamp) {
    for (uint32_t word = 0; word < CLUBD_PAGEWATCH_PAGE_WORDS; word++) {
        uint64_t bits = dirty[word];
        while (bits != 0) {
            uint32_t bit = (uint32_t)__builtin_ctzll(bits);
            uint32_t page = word * CLUBD_PAGEWATCH_BITS_PER_WORD + bit;
            if (page < watch->page_count) watch->page_touched[page] = stamp;
            bits &= bits - 1u;
        }
    }
}

static void pagewatch_fill_active_rights(const venue_people_people *people, uint8_t next[PEOPLE_CAP + 1]) {
    for (uint32_t person = 1; person <= PEOPLE_CAP; person++) {
        if (venue_people_active(people, person)) next[person] = MAY_IS_ACTIVE;
    }
}

static void pagewatch_fill_owner_rights(const root_page_ports *ports, uint8_t next[PEOPLE_CAP + 1]) {
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        uint32_t owner = clubd_page_owner(ports, place);
        if (owner >= 1 && owner <= PEOPLE_CAP) next[owner] |= MAY_IS_OWNER;
    }
}

void pagewatch_refresh_rights(clubd_pagewatch *watch, const root_page_ports *ports) {
    const venue_people_people *people = ports == NULL ? NULL : clubd_page_people(ports);
    const people_owners *owners = ports == NULL ? NULL : clubd_page_owners(ports);
    uint8_t next[PEOPLE_CAP + 1];
    if (people == NULL || owners == NULL) {
        watch->rights_cached = false;
        return;
    }
    memset(next, 0, sizeof next);
    pagewatch_fill_active_rights(people, next);
    pagewatch_fill_owner_rights(ports, next);
    if (watch->rights_cached && memcmp(watch->person_rights, next, sizeof next) != 0) {
        watch->config_version = pagewatch_next_version(watch);
    }
    memcpy(watch->person_rights, next, sizeof next);
    watch->rights_cached = true;
}

static void pagewatch_apply_span(clubd_pagewatch *watch, const clubd_pagewatch_kind_span *span) {
    uint64_t dirty[CLUBD_PAGEWATCH_PAGE_WORDS] = {0};
    uint64_t stamp;
    if (span->count == 0) return;
    stamp = pagewatch_next_version(watch);
    for (uint16_t offset = 0; offset < span->count; offset++) {
        uint16_t selector = watch->kind_selectors[span->first + offset];
        if (selector >= watch->selector_count) continue;
        watch->selector_touched[selector] = stamp;
        if (selector == watch->global_people_selector || selector == watch->global_owners_selector) {
            watch->rights_cached = false;
        }
        for (uint32_t word = 0; word < CLUBD_PAGEWATCH_PAGE_WORDS; word++) {
            dirty[word] |= watch->selector_pages[selector][word];
        }
    }
    pagewatch_mark_pages(watch, dirty, stamp);
}

static bool pagewatch_note_in_order(clubd_pagewatch *watch, uint16_t system, uint16_t kind) {
    uint32_t row_index;
    if (kind == EV_KIND_VERSION) {
        watch->needs_rebuild = true;
        pagewatch_bump_all(watch);
        return true;
    }
    row_index = pagewatch_kind_row(watch, system, kind);
    if (row_index == UINT32_MAX) {
        clubd_pagewatch_mark_gap(watch);
        return false;
    }
    pagewatch_apply_span(watch, &watch->kinds[row_index]);
    return true;
}

bool clubd_pagewatch_note(clubd_pagewatch *watch, uint16_t system, uint16_t kind, uint64_t seq) {
    if (watch == NULL || !watch->built) return false;
    if (system >= watch->system_count) {
        clubd_pagewatch_mark_gap(watch);
        return false;
    }
    if (seq < watch->seen_seq[system]) return true;
    if (seq > watch->seen_seq[system]) {
        watch->seen_seq[system] = seq + 1u;
        if (kind == EV_KIND_VERSION) watch->needs_rebuild = true;
        clubd_pagewatch_mark_gap(watch);
        return false;
    }
    watch->seen_seq[system] = seq + 1u;
    return pagewatch_note_in_order(watch, system, kind);
}

void clubd_pagewatch_mark_gap(clubd_pagewatch *watch) {
    if (watch == NULL) return;
    watch->gapped = true;
    watch->rights_cached = false;
    pagewatch_bump_all(watch);
}

static void pagewatch_advance_time(clubd_pagewatch *watch, int64_t minute, int32_t club_day) {
    if (minute != watch->last_minute) {
        watch->last_minute = minute;
        watch->minute_version = pagewatch_next_version(watch);
    }
    if (club_day != watch->last_club_day) {
        watch->last_club_day = club_day;
        watch->day_version = pagewatch_next_version(watch);
    }
}

void clubd_pagewatch_note_time(clubd_pagewatch *watch, int64_t now_utc) {
    int64_t minute;
    int32_t club_day;
    if (watch == NULL) return;
    minute = pagewatch_minute_of(now_utc);
    club_day = pagewatch_club_day_of(now_utc);
    if (!watch->have_time) {
        watch->last_minute = minute;
        watch->last_club_day = club_day;
        watch->have_time = true;
        return;
    }
    pagewatch_advance_time(watch, minute, club_day);
}

void clubd_pagewatch_note_config(clubd_pagewatch *watch, uint64_t off_bits, uint64_t press_bits) {
    if (watch == NULL) return;
    if (off_bits == watch->off_bits && press_bits == watch->press_bits) return;
    if (off_bits != watch->off_bits) watch->needs_rebuild = true;
    watch->off_bits = off_bits;
    watch->press_bits = press_bits;
    watch->config_version = pagewatch_next_version(watch);
}

void clubd_pagewatch_note_system_mark(clubd_pagewatch *watch, uint64_t mark) {
    if (watch == NULL) return;
    watch->system_mark_unsure = false;
    if (!watch->have_system_mark) {
        watch->last_system_mark = mark;
        watch->have_system_mark = true;
        return;
    }
    if (mark != watch->last_system_mark) {
        watch->last_system_mark = mark;
        watch->system_mark_version = pagewatch_next_version(watch);
    }
}

void clubd_pagewatch_note_store_mark(clubd_pagewatch *watch, uint64_t mark) {
    if (watch == NULL) return;
    watch->store_mark_unsure = false;
    if (!watch->have_store_mark) {
        watch->last_store_mark = mark;
        watch->have_store_mark = true;
        return;
    }
    if (mark != watch->last_store_mark) {
        watch->last_store_mark = mark;
        watch->store_mark_version = pagewatch_next_version(watch);
    }
}

static bool pagewatch_times_same(const clubd_pagewatch_times *first, const clubd_pagewatch_times *second) {
    return first->sums == second->sums && first->minute == second->minute && first->days_unread == second->days_unread &&
           first->requests == second->requests && first->known == second->known;
}

static void pagewatch_refresh_system(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    if (world->ports == NULL || world->ports->times == NULL) {
        watch->system_mark_unsure = true;
        return;
    }
    const root_page_times times = world->ports->times(world->ports->context);
    const clubd_pagewatch_times seen = {.sums = times.sums, .minute = pagewatch_minute_of(world->now_utc), .days_unread = times.days_unread,
                                        .requests = times.sums == NULL ? 0 : times.sums->requests, .known = times.known};
    if (watch->have_system_mark && !watch->system_mark_unsure && pagewatch_times_same(&watch->seen_times, &seen)) return;
    watch->seen_times = seen;
    clubd_pagewatch_note_system_mark(watch, clubd_page_system_mark(&watch->system, world->ports, world->now_utc));
}

bool pagewatch_refresh_non_events(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    clubd_pagewatch_note_time(watch, world->now_utc);
    if (watch->system_page_present) pagewatch_refresh_system(watch, world);
    if (watch->keys_page_present) {
        if (world->has_keys && world->keys != NULL) {
            clubd_pagewatch_note_store_mark(watch, clubd_page_store_mark(world->keys));
        } else {
            watch->store_mark_unsure = true;
        }
    }
    return true;
}

static uint64_t pagewatch_epoch_of(uint64_t starts) {
    if (starts == 0) return 1u;
    return starts < PAGEWATCH_VERSION_MASK ? starts : PAGEWATCH_VERSION_MASK;
}

static bool pagewatch_world_ready(const clubd_pagewatch_world *world) {
    return world != NULL && world->plan != NULL && pagewatch_log(world->ports).plan != NULL;
}

static bool pagewatch_same_place(evfollow_place first, evfollow_place second) {
    return first.offset == second.offset && first.group == second.group && first.crc == second.crc;
}

static bool pagewatch_follow_open_ready(const evfollow *follower) {
    return follower != NULL && evfollow_is_open(follower);
}

static bool pagewatch_follow_result_ok(evfollow_rc result) {
    return result == EVFOLLOW_NONE;
}

static bool pagewatch_has_new_events(const clubd_pagewatch *watch, const root_page_ports *ports) {
    for (uint16_t system = 0; system < watch->system_count; system++) {
        if (pagewatch_next_seq(ports, system) > watch->seen_seq[system]) return true;
    }
    return false;
}

static bool pagewatch_follow_aligned(const clubd_pagewatch *watch, const evfollow *follower) {
    return watch->have_follow && pagewatch_follow_open_ready(follower) &&
           pagewatch_same_place(evfollow_at(follower), watch->follow_place);
}

static bool pagewatch_follow_needs_drain(const clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    if (watch->follow_unsure || !pagewatch_follow_aligned(watch, world->follower)) return true;
    return pagewatch_has_new_events(watch, world->ports);
}

static bool pagewatch_fail_follow(clubd_pagewatch *watch) {
    watch->unsure = true;
    watch->follow_unsure = true;
    watch->have_follow = false;
    watch->needs_rebuild = true;
    clubd_pagewatch_mark_gap(watch);
    return false;
}

static bool pagewatch_follow_skip(void *context, const rawfile_record *record) {
    uint64_t *count = context;
    if (record == NULL) return false;
    if (count != NULL) *count += 1u;
    return true;
}

static const evfollow_visit_ops pagewatch_skips = {.call = pagewatch_follow_skip};

static bool pagewatch_drain_follow(clubd_pagewatch *watch, evfollow *follower) {
    uint64_t skipped = 0;
    const evfollow_visit visit = {.ops = &pagewatch_skips, .context = &skipped};
    if (!pagewatch_follow_open_ready(follower)) return pagewatch_fail_follow(watch);
    if (!pagewatch_follow_result_ok(evfollow_read(follower, NULL, visit, NULL))) return pagewatch_fail_follow(watch);
    watch->follow_place = evfollow_at(follower);
    watch->have_follow = true;
    watch->follow_unsure = false;
    return true;
}

static void pagewatch_reset_marks(clubd_pagewatch *watch) {
    watch->have_time = false;
    watch->have_system_mark = false;
    watch->have_store_mark = false;
    watch->system_mark_unsure = false;
    watch->store_mark_unsure = false;
}

static bool pagewatch_rebuild(clubd_pagewatch *watch, const clubd_pagewatch_world *world, uint64_t stamp, bool need_drain) {
    pagewatch_reset_marks(watch);
    if (!pagewatch_build_tables(watch, world)) {
        watch->built = false;
        watch->unsure = true;
        return false;
    }
    if (need_drain && !pagewatch_drain_follow(watch, world->follower)) return false;
    watch->unsure = false;
    watch->gapped = false;
    pagewatch_reset_stamps(watch, stamp);
    return pagewatch_refresh_non_events(watch, world);
}

bool clubd_pagewatch_init(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    uint64_t epoch;
    if (watch == NULL) return false;
    memset(watch, 0, sizeof *watch);
    if (!pagewatch_world_ready(world) || pagewatch_log(world->ports).starts >= PAGEWATCH_VERSION_MASK) {
        watch->unsure = true;
        return false;
    }
    epoch = pagewatch_epoch_of(pagewatch_log(world->ports).starts);
    watch->start_epoch = epoch;
    watch->version = (epoch << PAGEWATCH_VERSION_SHIFT) | 1u;
    return pagewatch_rebuild(watch, world, watch->version, world->follower != NULL);
}

typedef struct pagewatch_scan_ctx {
    clubd_pagewatch *watch;
    bool healthy;
} pagewatch_scan_ctx;

static bool pagewatch_fail_scan(pagewatch_scan_ctx *ctx) {
    ctx->healthy = false;
    return pagewatch_fail_follow(ctx->watch);
}

static bool pagewatch_follow_visit(void *context, const rawfile_record *record) {
    pagewatch_scan_ctx *ctx = context;
    uint16_t system;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system == 0) return pagewatch_fail_scan(ctx);
    system = ev_system_place(record->system);
    if (system >= ctx->watch->system_count) return pagewatch_fail_scan(ctx);
    if (record->head.seq < ctx->watch->seen_seq[system]) return true;
    if (!clubd_pagewatch_note(ctx->watch, system, record->head.kind, record->head.seq)) {
        ctx->healthy = false;
        return false;
    }
    return true;
}

static bool pagewatch_host_matches_build(const clubd_pagewatch *watch, const root_page_ports *ports) {
    const root_page_log log = pagewatch_log(ports);
    if (log.starts != 0 && log.starts != watch->start_epoch) return false;
    if (log.plan->application != watch->application) return false;
    for (uint16_t system = 0; system < watch->system_count; system++) {
        if (log.versions[system].index != watch->versions[system]) return false;
        if (pagewatch_next_seq(ports, system) < watch->seen_seq[system]) return false;
    }
    return true;
}

static bool pagewatch_plan_matches_build(const clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    const screenbook_book *book = world->ports == NULL ? NULL : clubd_page_state(world->ports, screenbook_state_name, sizeof(screenbook_book));
    uint64_t book_changes = book == NULL ? 0 : screenbook_changes(book);
    if (book_changes != watch->book_changes || world->off_bits != watch->off_bits) return false;
    return world->plan->pages == NULL || world->plan->pages->changes == watch->plan_changes;
}

static bool pagewatch_needs_rebuild(const clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    if (!watch->built || watch->needs_rebuild || watch->unsure) return true;
    return !pagewatch_host_matches_build(watch, world->ports) || !pagewatch_plan_matches_build(watch, world);
}

static bool pagewatch_align_after_scan(clubd_pagewatch *watch, const root_page_ports *ports) {
    bool matched = true;
    for (uint16_t system = 0; system < watch->system_count; system++) {
        uint64_t next = pagewatch_next_seq(ports, system);
        if (watch->seen_seq[system] == next) continue;
        watch->seen_seq[system] = next;
        matched = false;
    }
    if (!matched) clubd_pagewatch_mark_gap(watch);
    return matched;
}

static const evfollow_visit_ops pagewatch_visits = {.call = pagewatch_follow_visit};

static bool pagewatch_catch_up(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    pagewatch_scan_ctx ctx = {.watch = watch, .healthy = true};
    const evfollow_visit visit = {.ops = &pagewatch_visits, .context = &ctx};
    evfollow_rc read_rc;
    if (!pagewatch_follow_aligned(watch, world->follower)) return pagewatch_fail_follow(watch);
    if (!pagewatch_has_new_events(watch, world->ports)) return true;
    read_rc = evfollow_read(world->follower, NULL, visit, NULL);
    if (!pagewatch_follow_result_ok(read_rc)) return pagewatch_fail_follow(watch);
    watch->follow_place = evfollow_at(world->follower);
    watch->follow_unsure = false;
    if (watch->needs_rebuild) return pagewatch_rebuild(watch, world, pagewatch_next_version(watch), false);
    return pagewatch_align_after_scan(watch, world->ports) && ctx.healthy;
}

static bool pagewatch_sync_epoch(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    const uint64_t starts = pagewatch_log(world->ports).starts;
    const uint64_t epoch = pagewatch_epoch_of(starts);
    if (starts >= PAGEWATCH_VERSION_MASK) {
        watch->unsure = true;
        return false;
    }
    watch->start_epoch = epoch;
    watch->version = (epoch << PAGEWATCH_VERSION_SHIFT) | 1u;
    return pagewatch_rebuild(watch, world, watch->version, true);
}

bool clubd_pagewatch_sync(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    if (watch == NULL || !pagewatch_world_ready(world)) {
        if (watch != NULL) watch->unsure = true;
        return false;
    }
    const uint64_t starts = pagewatch_log(world->ports).starts;
    if (starts != 0 && pagewatch_epoch_of(starts) != watch->start_epoch) {
        return pagewatch_sync_epoch(watch, world);
    }
    if (pagewatch_needs_rebuild(watch, world)) {
        return pagewatch_rebuild(watch, world, pagewatch_next_version(watch), pagewatch_follow_needs_drain(watch, world));
    }
    if (world->press_bits != watch->press_bits) clubd_pagewatch_note_config(watch, world->off_bits, world->press_bits);
    if (!pagewatch_catch_up(watch, world)) return false;
    if (!watch->rights_cached) pagewatch_refresh_rights(watch, world->ports);
    return pagewatch_refresh_non_events(watch, world);
}
