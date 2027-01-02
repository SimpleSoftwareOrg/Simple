#include "apps/club/clubd/pagewatch/src/pagewatch_internal.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "lib/base/core/hash.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/words/words.h"
#include "systems/money/money/view_month/view_month_sheet.h"

static const char PAGEWATCH_TRY[] = "try=";
static const char PAGEWATCH_NIGHT_MARKER[] = "{night}";
static const char PAGEWATCH_MONTH_NAME[] = "money_month";

bool pagewatch_address_has_try(core_str_t query) {
    core_str_t rest = query;
    core_str_t part = {0};
    core_str_t next = {0};
    while (rest.len > 0) {
        core_str_halve(rest, core_str_from_cstr("&"), &part, &next);
        if (core_str_starts_with(part, core_str_from_cstr(PAGEWATCH_TRY))) return true;
        rest = next;
    }
    return false;
}

uint32_t pagewatch_path_hash(core_str_t path) {
    return core_fnv1a32((const unsigned char *)path.ptr, path.len);
}

static bool pagewatch_match_static(const clubd_pagewatch *watch, core_str_t path, pageaddress *parsed, uint16_t *page_index) {
    uint32_t mask = CLUBD_PAGEWATCH_STATIC_HASH - 1u;
    uint32_t slot = pagewatch_path_hash(path) & mask;
    for (uint32_t step = 0; step < CLUBD_PAGEWATCH_STATIC_HASH; step++) {
        uint8_t value = watch->static_hash[(slot + step) & mask];
        uint16_t idx;
        if (value == 0) return false;
        idx = value;
        idx--;
        if (idx >= watch->page_count) continue;
        if (!core_str_eq(path, core_str_from_cstr(watch->patterns[idx]))) continue;
        *parsed = (pageaddress){.row = &watch->rows[idx]};
        *page_index = idx;
        return true;
    }
    return false;
}

static bool pagewatch_middle_plain(const char *start, size_t len) {
    return len > 0 && memchr(start, '/', len) == NULL;
}

static bool pagewatch_match_param(const clubd_pagewatch *watch, core_str_t path, pageaddress *parsed, uint16_t *page_index) {
    for (uint16_t index = 0; index < watch->param_route_count; index++) {
        const clubd_pagewatch_param_route *route = &watch->param_routes[index];
        core_str_t pattern = core_str_from_cstr(watch->patterns[route->page_index]);
        size_t fixed = (size_t)route->prefix_len + route->suffix_len;
        if (path.len <= fixed || path.len > PAGEADDRESS_TEXT_BYTES) continue;
        if (memcmp(path.ptr, pattern.ptr, route->prefix_len) != 0) continue;
        if (route->suffix_len > 0 &&
            memcmp(path.ptr + path.len - route->suffix_len, pattern.ptr + pattern.len - route->suffix_len, route->suffix_len) != 0) {
            continue;
        }
        if (!pagewatch_middle_plain(path.ptr + route->prefix_len, path.len - fixed)) continue;
        if (!pageaddress_read(&watch->rows[route->page_index], 1, path, parsed)) return false;
        *page_index = route->page_index;
        return true;
    }
    return false;
}

bool pagewatch_address_page(const clubd_pagewatch *watch, core_str_t path, pageaddress *parsed, uint16_t *page_index) {
    ptrdiff_t offset;
    if (path.len == 0 || path.ptr[0] != '/') return false;
    if (pagewatch_match_static(watch, path, parsed, page_index)) return true;
    if (pagewatch_match_param(watch, path, parsed, page_index)) return true;
    if (!watch->has_unindexed_routes) return false;
    if (!pageaddress_read(watch->rows, watch->page_count, path, parsed)) return false;
    offset = parsed->row - watch->rows;
    if (offset < 0 || offset >= watch->page_count) return false;
    return core_narrow_u16((uint64_t)offset, page_index);
}

bool pagewatch_valid_date_param(const pageaddress *parsed) {
    int32_t day = 0;
    if (parsed->path_count != 1) return true;
    if (core_str_find(core_str_from_cstr(parsed->row->pattern), core_str_from_cstr(PAGEWATCH_NIGHT_MARKER)) != CORE_NPOS) {
        return eutime_day_from_text(parsed->path[0], &day) && day > 0 && day <= WORDS_LAST_DAY;
    }
    if (strcmp(parsed->row->name, PAGEWATCH_MONTH_NAME) == 0) {
        return eutime_month_from_text(parsed->path[0], &day) && day >= VIEW_MONTH_SHEET_NIGHT_MIN && day <= VIEW_MONTH_SHEET_NIGHT_MAX;
    }
    return true;
}

static bool pagewatch_host_current(const clubd_pagewatch *watch, const root_page_ports *ports) {
    const root_page_log log = pagewatch_log(ports);
    if (log.plan == NULL || log.plan->application != watch->application) return false;
    if (log.starts != 0 && log.starts != watch->start_epoch) return false;
    for (uint16_t system = 0; system < watch->system_count; system++) {
        if (log.versions[system].index != watch->versions[system]) return false;
        if (pagewatch_next_seq(ports, system) != watch->seen_seq[system]) return false;
    }
    return true;
}

typedef struct pagewatch_access {
    uint16_t page_index;
    bool host_current;
    bool is_owner;
} pagewatch_access;

static bool pagewatch_person_sees(const clubd_pagewatch_ask *ask, const clubd_pagewatch_page *page, const may_person *rights) {
    may_asking asking = {.person = rights, .now_s = ask->now_utc, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    if (page->closed) return false;
    if (ask->viewer) return page->viewer_open;
    if ((rights->flags & MAY_IS_ACTIVE) == 0) return false;
    if (page->need.kind == SCREENBLOCK_BASIC || page->need.kind == SCREENBLOCK_OWN) return true;
    if (page->need.kind == SCREENBLOCK_OWNER) return (rights->flags & MAY_IS_OWNER) != 0;
    return clubd_plan_sees(&asking, &page->need);
}

static bool pagewatch_time_moved(const clubd_pagewatch *watch, const clubd_pagewatch_ask *ask, uint8_t flags) {
    if (!watch->have_time) return true;
    if (ask->by_minute && (flags & CLUBD_PAGEWATCH_TIME_MINUTE) != 0) {
        return pagewatch_minute_of(ask->now_utc) != watch->last_minute || watch->minute_version > ask->since;
    }
    return pagewatch_club_day_of(ask->now_utc) != watch->last_club_day || watch->day_version > ask->since;
}

static bool pagewatch_non_event_moved(const clubd_pagewatch *watch, uint64_t since, uint8_t flags, bool is_owner) {
    if (!is_owner) return false;
    if ((flags & CLUBD_PAGEWATCH_OUTSIDE_SYSTEM) != 0) {
        if (!watch->have_system_mark || watch->system_mark_unsure || watch->system_mark_version > since) return true;
    }
    if ((flags & CLUBD_PAGEWATCH_OUTSIDE_KEYS) != 0) {
        if (!watch->have_store_mark || watch->store_mark_unsure || watch->store_mark_version > since) return true;
    }
    return false;
}

static bool pagewatch_page_late(const clubd_pagewatch *watch, uint16_t page_index) {
    return (watch->pages[page_index].flags & CLUBD_PAGEWATCH_OUTSIDE_SYSTEM) != 0;
}

static bool pagewatch_events_moved(const clubd_pagewatch *watch, const clubd_pagewatch_ask *ask, uint16_t page_index) {
    const uint64_t touched = watch->page_touched[page_index];
    const bool waits = !ask->by_minute && pagewatch_page_late(watch, page_index);
    return touched > ask->since && (!waits || touched <= watch->system_told);
}

static bool pagewatch_since_moved(const clubd_pagewatch *watch, const clubd_pagewatch_ask *ask,
                                  uint16_t page_index, bool is_owner) {
    uint8_t flags = watch->pages[page_index].flags;
    if ((flags & CLUBD_PAGEWATCH_UNSURE) != 0) return true;
    if (ask->since == 0 || ask->since > watch->version || ask->since < watch->reset_version) return true;
    if (watch->config_version > ask->since) return true;
    if (pagewatch_events_moved(watch, ask, page_index)) return true;
    if (pagewatch_time_moved(watch, ask, flags)) return true;
    return pagewatch_non_event_moved(watch, ask->since, flags, is_owner);
}

static bool pagewatch_watch_ready(const clubd_pagewatch *watch, const clubd_pagewatch_ask *ask) {
    if (watch == NULL || ask == NULL || !watch->built || watch->unsure || watch->needs_rebuild) return false;
    return ask->ports != NULL;
}

static clubd_pagewatch_verdict pagewatch_parse_ask(const clubd_pagewatch *watch, core_str_t address, uint16_t *page_index) {
    core_str_t path = {0};
    core_str_t query = {0};
    pageaddress parsed;
    if (!core_str_split_once(address, core_str_from_cstr("?"), &path, &query)) path = address;
    if (pagewatch_address_has_try(query)) return CLUBD_PAGEWATCH_CHANGED;
    if (!pagewatch_address_page(watch, path, &parsed, page_index)) return CLUBD_PAGEWATCH_GONE;
    if (!pagewatch_valid_date_param(&parsed)) return CLUBD_PAGEWATCH_GONE;
    return CLUBD_PAGEWATCH_SAME;
}

static bool pagewatch_check_access(const clubd_pagewatch *watch, const clubd_pagewatch_ask *ask, pagewatch_access *access) {
    may_person rights = {0};
    bool has_rights = ask->viewer || clubd_page_rights(ask->ports, ask->person, &rights);
    if (!has_rights || !pagewatch_person_sees(ask, &watch->pages[access->page_index], &rights)) return false;
    access->is_owner = !ask->viewer && (rights.flags & MAY_IS_OWNER) != 0;
    return true;
}

clubd_pagewatch_verdict clubd_pagewatch_state(const clubd_pagewatch *watch, const clubd_pagewatch_ask *ask) {
    pagewatch_access access = {0};
    clubd_pagewatch_verdict parsed;
    if (!pagewatch_watch_ready(watch, ask)) return CLUBD_PAGEWATCH_CHANGED;
    parsed = pagewatch_parse_ask(watch, ask->address, &access.page_index);
    if (parsed != CLUBD_PAGEWATCH_SAME) return parsed;
    access.host_current = pagewatch_host_current(watch, ask->ports);
    if (!pagewatch_check_access(watch, ask, &access)) return CLUBD_PAGEWATCH_GONE;
    if (!access.host_current) return CLUBD_PAGEWATCH_CHANGED;
    return pagewatch_since_moved(watch, ask, access.page_index, access.is_owner) ? CLUBD_PAGEWATCH_CHANGED : CLUBD_PAGEWATCH_SAME;
}

bool clubd_pagewatch_has_try(core_str_t address) {
    core_str_t path = {0};
    core_str_t query = {0};
    return core_str_split_once(address, core_str_from_cstr("?"), &path, &query) && pagewatch_address_has_try(query);
}

uint64_t clubd_pagewatch_now(const clubd_pagewatch *watch) {
    if (watch == NULL || !watch->built || watch->unsure) return 0;
    return watch->version;
}

clubd_pagewatch_counts clubd_pagewatch_get_counts(const clubd_pagewatch *watch) {
    if (watch == NULL) return (clubd_pagewatch_counts){0};
    return (clubd_pagewatch_counts){.systems = watch->system_count,
                                    .kinds = watch->kind_count,
                                    .selectors = watch->selector_count,
                                    .kind_refs = watch->kind_ref_count,
                                    .pages = watch->page_count};
}

uint64_t clubd_pagewatch_selector_touched(const clubd_pagewatch *watch, uint16_t system, uint16_t selector) {
    uint32_t flat;
    if (watch == NULL || !watch->built || system >= watch->system_count) return 0;
    if (selector >= watch->system_selector_count[system]) return 0;
    flat = (uint32_t)watch->system_first_selector[system] + selector;
    return flat < watch->selector_count ? watch->selector_touched[flat] : 0;
}

bool pagewatch_page_watches_selector(const clubd_pagewatch *watch, uint16_t page_index, uint16_t selector) {
    uint32_t word = page_index / CLUBD_PAGEWATCH_BITS_PER_WORD;
    uint32_t bit = page_index % CLUBD_PAGEWATCH_BITS_PER_WORD;
    if (page_index >= watch->page_count || selector >= watch->selector_count) return false;
    return (watch->selector_pages[selector][word] & (UINT64_C(1) << bit)) != 0;
}

bool clubd_pagewatch_kind_touches_page(const clubd_pagewatch *watch, uint16_t system, uint16_t kind, uint16_t page_index) {
    uint32_t row_index;
    const clubd_pagewatch_kind_span *span;
    if (watch == NULL || !watch->built || page_index >= watch->page_count) return false;
    row_index = pagewatch_kind_row(watch, system, kind);
    if (row_index == UINT32_MAX) return true;
    span = &watch->kinds[row_index];
    for (uint16_t offset = 0; offset < span->count; offset++) {
        if (pagewatch_page_watches_selector(watch, page_index, watch->kind_selectors[span->first + offset])) return true;
    }
    return false;
}

bool clubd_pagewatch_page_index(const clubd_pagewatch *watch, core_str_t address, uint16_t *index) {
    core_str_t path = {0};
    core_str_t query = {0};
    pageaddress parsed;
    if (watch == NULL || index == NULL || !watch->built) return false;
    if (!core_str_split_once(address, core_str_from_cstr("?"), &path, &query)) path = address;
    return pagewatch_address_page(watch, path, &parsed, index);
}

bool clubd_pagewatch_tells_late(const clubd_pagewatch *watch, core_str_t address) {
    uint16_t page_index = 0;
    return !clubd_pagewatch_page_index(watch, address, &page_index) || pagewatch_page_late(watch, page_index);
}

uint8_t clubd_pagewatch_page_flags(const clubd_pagewatch *watch, uint16_t page_index) {
    if (watch == NULL || !watch->built || page_index >= watch->page_count) return CLUBD_PAGEWATCH_UNSURE;
    return watch->pages[page_index].flags;
}

const char *clubd_pagewatch_verdict_name(clubd_pagewatch_verdict verdict) {
    if (verdict == CLUBD_PAGEWATCH_SAME) return "SAME";
    if (verdict == CLUBD_PAGEWATCH_CHANGED) return "CHANGED";
    if (verdict == CLUBD_PAGEWATCH_GONE) return "GONE";
    return "UNKNOWN";
}
