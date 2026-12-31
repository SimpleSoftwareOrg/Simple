#include "apps/club/clubd/pagewatch/src/pagewatch_internal.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"
#include "apps/club/clubd/plan/clubd_page_plan_desk.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/face/face_collect_keys.h"
#include "apps/club/face/face_collect_system.h"
#include "apps/club/face/reach/face_states.h"
#include "lib/base/core/narrow.h"
#include "lib/rt/evplan/evplan.h"

static const char PAGEWATCH_WAIT_HOURS[] = "wait_hours_count";
static const char PAGEWATCH_WAIT_MINUTES[] = "wait_minutes_count";
static const char PAGEWATCH_SILENT_MINUTES[] = "silent_minutes_count";
static const char PAGEWATCH_PEOPLE_STATE[] = "venue.people";
static const char PAGEWATCH_OWNERS_STATE[] = "people.owners";
static const char PAGEWATCH_BOOK_STATE[] = "screenbook.book";

static uint16_t pagewatch_system_of_home(const clubd_pagewatch *watch, uint32_t home) {
    for (uint16_t system = 0; system < watch->system_count; system++) {
        if (home == (UINT32_C(1) << system)) return system;
    }
    return PAGEWATCH_NONE;
}

static uint16_t pagewatch_flat_selector(const clubd_pagewatch *watch, const evplan *plan, const char *name) {
    uint16_t system = pagewatch_system_of_home(watch, clubd_page_home(name));
    uint16_t local;
    uint32_t flat;
    uint16_t result = PAGEWATCH_NONE;
    if (system == PAGEWATCH_NONE) return PAGEWATCH_NONE;
    local = evplan_selector_named(plan, system, name);
    if (local == EVPLAN_NONE || local >= watch->system_selector_count[system]) return PAGEWATCH_NONE;
    flat = (uint32_t)watch->system_first_selector[system] + local;
    if (flat < watch->selector_count && core_narrow_u16(flat, &result)) return result;
    return PAGEWATCH_NONE;
}

static void pagewatch_mark_selector_page(clubd_pagewatch *watch, uint16_t selector, uint16_t page_index) {
    uint32_t word = page_index / CLUBD_PAGEWATCH_BITS_PER_WORD;
    uint32_t bit = page_index % CLUBD_PAGEWATCH_BITS_PER_WORD;
    if (selector >= watch->selector_count || page_index >= CLUBD_PAGEWATCH_PAGES_MAX) return;
    watch->selector_pages[selector][word] |= UINT64_C(1) << bit;
}

static bool pagewatch_text_has_clock(core_str_t text) {
    if (core_str_find(text, core_str_from_cstr(PAGEWATCH_WAIT_HOURS)) != CORE_NPOS) return true;
    if (core_str_find(text, core_str_from_cstr(PAGEWATCH_WAIT_MINUTES)) != CORE_NPOS) return true;
    return core_str_find(text, core_str_from_cstr(PAGEWATCH_SILENT_MINUTES)) != CORE_NPOS;
}

static bool pagewatch_selector_exists(const clubd_pagewatch *watch, uint32_t first, uint16_t count, uint16_t flat) {
    for (uint16_t index = 0; index < count; index++) {
        if (watch->kind_selectors[first + index] == flat) return true;
    }
    return false;
}

static bool pagewatch_add_kind_ref(clubd_pagewatch *watch, clubd_pagewatch_kind_span *span, uint16_t flat) {
    uint32_t place;
    if (pagewatch_selector_exists(watch, span->first, span->count, flat)) return true;
    place = (uint32_t)span->first + span->count;
    if (place >= CLUBD_PAGEWATCH_KIND_REFS_MAX || span->count == UINT16_MAX) return false;
    watch->kind_selectors[place] = flat;
    span->count++;
    watch->kind_ref_count = place + 1u;
    return true;
}

static bool pagewatch_fill_kind_refs(clubd_pagewatch *watch, const evplan *plan, uint16_t system, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(plan, system, kind);
    uint32_t row_index = pagewatch_kind_row(watch, system, kind);
    clubd_pagewatch_kind_span *span;
    if (row == NULL || row_index == UINT32_MAX) return false;
    span = &watch->kinds[row_index];
    if (!core_narrow_u16(watch->kind_ref_count, &span->first)) return false;
    span->count = 0;
    for (uint16_t fold = 0; fold < row->fold_count; fold++) {
        const evplan_ref *ref = evplan_ref_at(plan, row->folds + fold);
        uint32_t flat = 0;
        uint16_t flat_u16 = 0;
        if (ref == NULL || ref->selector >= watch->system_selector_count[system]) return false;
        flat = (uint32_t)watch->system_first_selector[system] + ref->selector;
        if (!core_narrow_u16(flat, &flat_u16) || !pagewatch_add_kind_ref(watch, span, flat_u16)) return false;
    }
    return true;
}

static bool pagewatch_build_system_kinds(clubd_pagewatch *watch, const evplan *plan, uint16_t system) {
    const evplan_system *layout = &plan->systems[system];
    for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
        uint16_t entries = layout->scope_entries[scope];
        if (watch->kind_count + entries > CLUBD_PAGEWATCH_KINDS_MAX) return false;
        watch->first_kind[system][scope] = watch->kind_count;
        watch->scope_entries[system][scope] = entries;
        watch->kind_count += entries;
        for (uint16_t index = 0; index < entries; index++) {
            uint16_t kind = 0;
            if (!core_narrow_u16((uint32_t)scope * EV_SCOPE_KINDS + index, &kind)) return false;
            if (!pagewatch_fill_kind_refs(watch, plan, system, kind)) return false;
        }
    }
    return true;
}

static bool pagewatch_build_events(clubd_pagewatch *watch, const evplan *plan) {
    uint16_t systems = evplan_system_count(plan);
    uint32_t total_selectors = 0;
    if (systems == 0 || systems > CLUBD_PAGEWATCH_SYSTEMS_MAX) return false;
    watch->system_count = systems;
    for (uint16_t system = 0; system < systems; system++) {
        uint16_t count = plan->systems[system].selector_count;
        if (!core_narrow_u16(total_selectors, &watch->system_first_selector[system])) return false;
        if (total_selectors + count > CLUBD_PAGEWATCH_SELECTORS_MAX) return false;
        watch->system_selector_count[system] = count;
        total_selectors += count;
    }
    if (!core_narrow_u16(total_selectors, &watch->selector_count)) return false;
    for (uint16_t system = 0; system < systems; system++) {
        if (!pagewatch_build_system_kinds(watch, plan, system)) return false;
    }
    return true;
}

static void pagewatch_add_look(clubd_pagewatch *watch, const evplan *plan, uint16_t page_index, const face_look *look) {
    const char *const *names = NULL;
    uint32_t count;
    if (look == NULL) {
        watch->pages[page_index].flags |= CLUBD_PAGEWATCH_UNSURE;
        return;
    }
    count = face_states_of(look, &names);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t flat = pagewatch_flat_selector(watch, plan, names[index]);
        if (flat == PAGEWATCH_NONE) watch->pages[page_index].flags |= CLUBD_PAGEWATCH_UNSURE;
        else pagewatch_mark_selector_page(watch, flat, page_index);
    }
    if (face_is_system(look)) watch->pages[page_index].flags |= CLUBD_PAGEWATCH_OUTSIDE_SYSTEM;
    if (face_is_keys(look)) watch->pages[page_index].flags |= CLUBD_PAGEWATCH_OUTSIDE_KEYS;
}

typedef struct pagewatch_page_ctx {
    clubd_pagewatch *watch;
    const evplan *plan;
    const screenfile_desk *desk;
    const clubd_choice *choice;
    uint16_t page_index;
} pagewatch_page_ctx;

__attribute__((noinline)) static void pagewatch_scan_block_text(const pagewatch_page_ctx *ctx, const screenfile_ask *ask) {
    screenfile_glance glance;
    if (pagewatch_text_has_clock(ask->text)) ctx->watch->pages[ctx->page_index].flags |= CLUBD_PAGEWATCH_TIME_MINUTE;
    if (!screenfile_glance_at(ctx->desk, ask, &glance)) {
        ctx->watch->pages[ctx->page_index].flags |= CLUBD_PAGEWATCH_UNSURE;
        return;
    }
    for (uint32_t index = 0; index < glance.look_count; index++) {
        pagewatch_add_look(ctx->watch, ctx->plan, ctx->page_index, glance.looks[index]);
    }
}

static void pagewatch_scan_block(const pagewatch_page_ctx *ctx, core_str_t block_name) {
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(ctx->choice, SCREENBOOK_BLOCK, block_name, texts);
    if (count == 0) {
        ctx->watch->pages[ctx->page_index].flags |= CLUBD_PAGEWATCH_UNSURE;
        return;
    }
    for (uint32_t index = 0; index < count; index++) {
        const screenfile_ask ask = clubd_plan_ask(block_name, texts[index]);
        pagewatch_scan_block_text(ctx, &ask);
    }
}

static bool pagewatch_copy_cstr(char *into, size_t capacity, const char *from) {
    size_t length;
    if (from == NULL) return false;
    length = strlen(from);
    if (length >= capacity) return false;
    memcpy(into, from, length);
    into[length] = '\0';
    return true;
}

static void pagewatch_add_globals(clubd_pagewatch *watch, uint16_t page_index) {
    if (watch->global_people_selector == PAGEWATCH_NONE ||
        watch->global_owners_selector == PAGEWATCH_NONE ||
        watch->global_book_selector == PAGEWATCH_NONE) {
        watch->pages[page_index].flags |= CLUBD_PAGEWATCH_UNSURE;
        return;
    }
    pagewatch_mark_selector_page(watch, watch->global_people_selector, page_index);
    pagewatch_mark_selector_page(watch, watch->global_owners_selector, page_index);
    pagewatch_mark_selector_page(watch, watch->global_book_selector, page_index);
}

static void pagewatch_fill_page_flags(clubd_pagewatch *watch, const clubd_pagewatch_world *world,
                                      uint16_t index, const clubd_page_about *about) {
    const pageaddress_row *row = &world->plan->pages->rows[index];
    may_asking viewer = {.person = NULL, .caller = MAY_CALLER_VIEWER, .door = MAY_DOOR_PAGE, .now_s = world->now_utc};
    watch->pages[index].need = about->need;
    watch->pages[index].closed = about->closed;
    watch->pages[index].viewer_open = clubd_plan_leads_in(world->plan, &viewer, row);
    if ((watch->pages[index].flags & CLUBD_PAGEWATCH_OUTSIDE_SYSTEM) != 0) watch->system_page_present = true;
    if ((watch->pages[index].flags & CLUBD_PAGEWATCH_OUTSIDE_KEYS) != 0) watch->keys_page_present = true;
}

static bool pagewatch_init_page_row(clubd_pagewatch *watch, uint16_t index, const pageaddress_row *row) {
    if (!pagewatch_copy_cstr(watch->names[index], sizeof watch->names[index], row->name)) return false;
    if (!pagewatch_copy_cstr(watch->patterns[index], sizeof watch->patterns[index], row->pattern)) return false;
    watch->rows[index] = (pageaddress_row){.name = watch->names[index], .pattern = watch->patterns[index], .area = row->area,
                                           .takes = row->takes};
    pagewatch_add_globals(watch, index);
    return true;
}

__attribute__((noinline)) static bool pagewatch_build_page(clubd_pagewatch *watch, const clubd_pagewatch_world *world,
                                                           const screenfile_desk *desk, uint16_t index) {
    const clubd_pages *pages = world->plan->pages;
    const pageaddress_row *row = &pages->rows[index];
    const clubd_page_about *about = &pages->about[index];
    const clubd_try none = {0};
    const clubd_choice choice = {.book = world->plan->book, .tried = &none, .shelf = NULL, .page_kept = about->kept};
    uint8_t state = 0;
    size_t mark = core_arena_mark(desk->room);
    const screenfile_page *document;
    const pagewatch_page_ctx ctx = {.watch = watch, .plan = &world->host->plan, .desk = desk, .choice = &choice, .page_index = index};
    if (!pagewatch_init_page_row(watch, index, row)) return false;
    document = clubd_plan_document(desk, &choice, core_str_from_cstr(row->name), &state);
    if (document == NULL) watch->pages[index].flags |= CLUBD_PAGEWATCH_UNSURE;
    for (uint32_t entry = 0; document != NULL && entry < document->entry_count; entry++) {
        pagewatch_scan_block(&ctx, core_str_from_cstr(document->entries[entry].block));
    }
    pagewatch_fill_page_flags(watch, world, index, about);
    return core_arena_reset_to(desk->room, mark);
}

static void pagewatch_record_host(clubd_pagewatch *watch, const evhost *host) {
    watch->application = host->plan.application;
    for (uint16_t system = 0; system < watch->system_count; system++) {
        watch->versions[system] = host->versions[system].index;
        watch->seen_seq[system] = evhost_next_seq(host, system);
    }
}

static bool pagewatch_build_pages(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    const clubd_pages *pages = world->plan->pages;
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    if (pages == NULL || !pages->made || pages->count == 0 || pages->count > CLUBD_PAGEWATCH_PAGES_MAX) return false;
    watch->page_count = pages->count;
    watch->plan_changes = pages->changes;
    watch->global_people_selector = pagewatch_flat_selector(watch, &world->host->plan, PAGEWATCH_PEOPLE_STATE);
    watch->global_owners_selector = pagewatch_flat_selector(watch, &world->host->plan, PAGEWATCH_OWNERS_STATE);
    watch->global_book_selector = pagewatch_flat_selector(watch, &world->host->plan, PAGEWATCH_BOOK_STATE);
    clubd_screens_desk_in(world->plan->screens, &desk, &room, &scratch);
    for (uint16_t index = 0; index < watch->page_count; index++) {
        if (!pagewatch_build_page(watch, world, &desk, index)) return false;
    }
    return true;
}

static bool pagewatch_insert_static_route(clubd_pagewatch *watch, core_str_t pattern, uint16_t page_index) {
    uint32_t mask = CLUBD_PAGEWATCH_STATIC_HASH - 1u;
    uint32_t slot = pagewatch_path_hash(pattern) & mask;
    uint8_t value = 0;
    if (!core_narrow_u8((uint64_t)page_index + 1u, &value)) return false;
    for (uint32_t step = 0; step < CLUBD_PAGEWATCH_STATIC_HASH; step++) {
        uint32_t place = (slot + step) & mask;
        if (watch->static_hash[place] != 0) continue;
        watch->static_hash[place] = value;
        return true;
    }
    return false;
}

static bool pagewatch_insert_param_route(clubd_pagewatch *watch, core_str_t pattern, uint16_t page_index) {
    const char *open = memchr(pattern.ptr, '{', pattern.len);
    const char *close = open == NULL ? NULL : memchr(open, '}', pattern.len - (size_t)(open - pattern.ptr));
    const char *second = close == NULL ? NULL : memchr(close + 1, '{', pattern.len - (size_t)(close + 1 - pattern.ptr));
    clubd_pagewatch_param_route entry = {0};
    if (open == NULL || close == NULL || second != NULL) return false;
    if (watch->param_route_count >= CLUBD_PAGEWATCH_PARAM_ROUTES_MAX) return false;
    if (!core_narrow_u16((size_t)(open - pattern.ptr), &entry.prefix_len)) return false;
    if (!core_narrow_u16(pattern.len - (size_t)(close + 1 - pattern.ptr), &entry.suffix_len)) return false;
    entry.page_index = page_index;
    watch->param_routes[watch->param_route_count] = entry;
    watch->param_route_count++;
    return true;
}

static void pagewatch_sort_param_routes(clubd_pagewatch *watch) {
    for (uint16_t outer = 0; outer < watch->param_route_count; outer++) {
        for (uint16_t inner = outer + 1u; inner < watch->param_route_count; inner++) {
            uint32_t left = (uint32_t)watch->param_routes[outer].prefix_len + watch->param_routes[outer].suffix_len;
            uint32_t right = (uint32_t)watch->param_routes[inner].prefix_len + watch->param_routes[inner].suffix_len;
            if (right <= left) continue;
            clubd_pagewatch_param_route kept = watch->param_routes[outer];
            watch->param_routes[outer] = watch->param_routes[inner];
            watch->param_routes[inner] = kept;
        }
    }
}

static void pagewatch_index_routes(clubd_pagewatch *watch) {
    watch->param_route_count = 0;
    watch->has_unindexed_routes = false;
    memset(watch->static_hash, 0, sizeof watch->static_hash);
    for (uint16_t index = 0; index < watch->page_count; index++) {
        core_str_t pattern = core_str_from_cstr(watch->patterns[index]);
        bool indexed = memchr(pattern.ptr, '{', pattern.len) == NULL
                           ? pagewatch_insert_static_route(watch, pattern, index)
                           : pagewatch_insert_param_route(watch, pattern, index);
        if (!indexed) watch->has_unindexed_routes = true;
    }
    pagewatch_sort_param_routes(watch);
}

static void pagewatch_clear_tables(clubd_pagewatch *watch) {
    watch->kind_count = 0;
    watch->kind_ref_count = 0;
    watch->selector_count = 0;
    watch->page_count = 0;
    watch->param_route_count = 0;
    watch->has_unindexed_routes = false;
    watch->system_page_present = false;
    watch->keys_page_present = false;
    watch->rights_cached = false;
    memset(watch->first_kind, 0, sizeof watch->first_kind);
    memset(watch->scope_entries, 0, sizeof watch->scope_entries);
    memset(watch->kinds, 0, sizeof watch->kinds);
    memset(watch->selector_pages, 0, sizeof watch->selector_pages);
    memset(watch->pages, 0, sizeof watch->pages);
    memset(watch->rows, 0, sizeof watch->rows);
    memset(watch->static_hash, 0, sizeof watch->static_hash);
    memset(watch->person_rights, 0, sizeof watch->person_rights);
}

static bool pagewatch_prepare_plan(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    const screenbook_book *book = world->ports == NULL ? NULL : clubd_page_state(world->ports, screenbook_state_name, sizeof(screenbook_book));
    clubd_plan_off_set_in(world->plan, world->off_bits);
    if (!clubd_plan_fresh_in(world->plan, book)) return false;
    watch->book_changes = book == NULL ? 0 : screenbook_changes(book);
    watch->off_bits = world->off_bits;
    watch->press_bits = world->press_bits;
    return true;
}

bool pagewatch_build_tables(clubd_pagewatch *watch, const clubd_pagewatch_world *world) {
    pagewatch_clear_tables(watch);
    if (!pagewatch_prepare_plan(watch, world)) return false;
    if (!pagewatch_build_events(watch, &world->host->plan)) return false;
    if (!pagewatch_build_pages(watch, world)) return false;
    pagewatch_index_routes(watch);
    pagewatch_refresh_rights(watch, world->ports);
    pagewatch_record_host(watch, world->host);
    watch->needs_rebuild = false;
    watch->built = true;
    return true;
}
