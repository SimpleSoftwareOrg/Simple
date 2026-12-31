#ifndef APPS_CLUB_CLUBD_PAGEWATCH_CLUBD_PAGEWATCH_H
#define APPS_CLUB_CLUBD_PAGEWATCH_CLUBD_PAGEWATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/club_host_sizes.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/system/clubd_page_system.h"
#include "apps/club/face/keycard/keycard.h"
#include "lib/base/core/str.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/view/pageaddress/pageaddress.h"
#include "lib/view/screenblock/screenblock.h"
#include "systems/venue/people/catalog/people_catalog.h"

enum {
    CLUBD_PAGEWATCH_SYSTEMS_MAX = EV_MAX_SYSTEMS,
    CLUBD_PAGEWATCH_KINDS_MAX = 1280,
    CLUBD_PAGEWATCH_SELECTORS_MAX = 512,
    CLUBD_PAGEWATCH_KIND_REFS_MAX = 3072,
    CLUBD_PAGEWATCH_PAGES_MAX = PAGEADDRESS_ROWS_MAX,
    CLUBD_PAGEWATCH_NAME_BYTES = 25,
    CLUBD_PAGEWATCH_STATIC_HASH = 64,
    CLUBD_PAGEWATCH_PARAM_ROUTES_MAX = 32,
    CLUBD_PAGEWATCH_PAGE_WORDS = 2,
    CLUBD_PAGEWATCH_BITS_PER_WORD = 64,
    CLUBD_PAGEWATCH_ROOM_MAX = 65536,
    CLUBD_PAGEWATCH_FOLLOW_ALIGN = 8,
    CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES = CLUB_GROUP_BYTES + EVFOLLOW_COMMIT_BYTES
};

enum {
    CLUBD_PAGEWATCH_OUTSIDE_SYSTEM = 1u << 0,
    CLUBD_PAGEWATCH_OUTSIDE_KEYS = 1u << 1,
    CLUBD_PAGEWATCH_TIME_MINUTE = 1u << 2,
    CLUBD_PAGEWATCH_UNSURE = 1u << 3
};

typedef enum clubd_pagewatch_verdict {
    CLUBD_PAGEWATCH_SAME = 0,
    CLUBD_PAGEWATCH_CHANGED,
    CLUBD_PAGEWATCH_GONE
} clubd_pagewatch_verdict;

typedef struct clubd_pagewatch_kind_span {
    uint16_t first;
    uint16_t count;
} clubd_pagewatch_kind_span;

typedef struct clubd_pagewatch_param_route {
    uint16_t prefix_len;
    uint16_t suffix_len;
    uint16_t page_index;
    uint16_t reserved;
} clubd_pagewatch_param_route;

typedef struct clubd_pagewatch_page {
    screenblock_need need;
    uint8_t flags;
    bool closed;
    bool viewer_open;
    uint8_t reserved;
} clubd_pagewatch_page;

typedef struct clubd_pagewatch_counts {
    uint32_t systems;
    uint32_t kinds;
    uint32_t selectors;
    uint32_t kind_refs;
    uint32_t pages;
    uint32_t reserved;
} clubd_pagewatch_counts;

typedef struct clubd_pagewatch_world {
    evfollow *follower;
    clubd_plan_desk *plan;
    const root_page_ports *ports;
    const keycard_ask *keys;
    int64_t now_utc;
    uint64_t off_bits;
    uint64_t press_bits;
    bool has_keys;
    uint8_t reserved[7];
} clubd_pagewatch_world;

typedef struct clubd_pagewatch_ask {
    const root_page_ports *ports;
    core_str_t address;
    uint64_t since;
    int64_t now_utc;
    uint32_t person;
    bool viewer;
    bool by_minute;
    uint8_t reserved[2];
} clubd_pagewatch_ask;

typedef struct clubd_pagewatch_times {
    const timesums *sums;
    int64_t minute;
    int64_t days_unread;
    uint32_t requests;
    bool known;
    uint8_t reserved[3];
} clubd_pagewatch_times;

typedef struct clubd_pagewatch {
    const ev_application *application;
    uint64_t start_epoch;
    uint64_t version;
    uint64_t reset_version;
    uint64_t config_version;
    uint64_t system_mark_version;
    uint64_t store_mark_version;
    uint64_t minute_version;
    uint64_t day_version;
    uint64_t last_system_mark;
    clubd_pagewatch_times seen_times;
    uint64_t last_store_mark;
    uint64_t off_bits;
    uint64_t press_bits;
    uint64_t book_changes;
    uint64_t plan_changes;
    evfollow_place follow_place;
    int64_t last_minute;
    int32_t last_club_day;
    uint16_t system_count;
    uint16_t selector_count;
    uint32_t kind_count;
    uint32_t kind_ref_count;
    uint16_t page_count;
    uint16_t global_people_selector;
    uint16_t global_owners_selector;
    uint16_t global_book_selector;
    uint16_t param_route_count;
    uint8_t static_hash[CLUBD_PAGEWATCH_STATIC_HASH];
    clubd_pagewatch_param_route param_routes[CLUBD_PAGEWATCH_PARAM_ROUTES_MAX];
    uint8_t person_rights[PEOPLE_CAP + 1];
    uint16_t versions[CLUBD_PAGEWATCH_SYSTEMS_MAX];
    uint16_t system_first_selector[CLUBD_PAGEWATCH_SYSTEMS_MAX];
    uint16_t system_selector_count[CLUBD_PAGEWATCH_SYSTEMS_MAX];
    uint64_t seen_seq[CLUBD_PAGEWATCH_SYSTEMS_MAX];
    uint32_t first_kind[CLUBD_PAGEWATCH_SYSTEMS_MAX][EV_SCOPE_COUNT];
    uint16_t scope_entries[CLUBD_PAGEWATCH_SYSTEMS_MAX][EV_SCOPE_COUNT];
    clubd_pagewatch_kind_span kinds[CLUBD_PAGEWATCH_KINDS_MAX];
    uint16_t kind_selectors[CLUBD_PAGEWATCH_KIND_REFS_MAX];
    uint64_t selector_pages[CLUBD_PAGEWATCH_SELECTORS_MAX][CLUBD_PAGEWATCH_PAGE_WORDS];
    uint64_t selector_touched[CLUBD_PAGEWATCH_SELECTORS_MAX];
    uint64_t page_touched[CLUBD_PAGEWATCH_PAGES_MAX];
    pageaddress_row rows[CLUBD_PAGEWATCH_PAGES_MAX];
    char names[CLUBD_PAGEWATCH_PAGES_MAX][CLUBD_PAGEWATCH_NAME_BYTES];
    char patterns[CLUBD_PAGEWATCH_PAGES_MAX][PAGEADDRESS_TEXT_BYTES];
    clubd_pagewatch_page pages[CLUBD_PAGEWATCH_PAGES_MAX];
    clubd_page_system system;
    bool built;
    bool needs_rebuild;
    bool gapped;
    bool unsure;
    bool have_time;
    bool have_system_mark;
    bool have_store_mark;
    bool system_mark_unsure;
    bool store_mark_unsure;
    bool system_page_present;
    bool keys_page_present;
    bool rights_cached;
    bool has_unindexed_routes;
    bool have_follow;
    bool follow_unsure;
    uint8_t reserved[1];
} clubd_pagewatch;

_Static_assert(CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES >= EVFOLLOW_MIN_BUFFER_BYTES,
               "follower buffer holds at least the minimum evfollow window");

_Static_assert(CLUBD_PAGEWATCH_PAGE_WORDS * CLUBD_PAGEWATCH_BITS_PER_WORD == CLUBD_PAGEWATCH_PAGES_MAX,
               "page bitset covers every page slot");
_Static_assert(sizeof(clubd_pagewatch) <= CLUBD_PAGEWATCH_ROOM_MAX, "pagewatch fits its fixed room budget");

__attribute__((warn_unused_result)) bool clubd_pagewatch_init(clubd_pagewatch *watch, const clubd_pagewatch_world *world);
__attribute__((warn_unused_result)) bool clubd_pagewatch_sync(clubd_pagewatch *watch, const clubd_pagewatch_world *world);
__attribute__((warn_unused_result)) bool clubd_pagewatch_note(clubd_pagewatch *watch, uint16_t system, uint16_t kind, uint64_t seq);
void clubd_pagewatch_mark_gap(clubd_pagewatch *watch);
void clubd_pagewatch_note_time(clubd_pagewatch *watch, int64_t now_utc);
void clubd_pagewatch_note_config(clubd_pagewatch *watch, uint64_t off_bits, uint64_t press_bits);
void clubd_pagewatch_note_system_mark(clubd_pagewatch *watch, uint64_t mark);
void clubd_pagewatch_note_store_mark(clubd_pagewatch *watch, uint64_t mark);
__attribute__((warn_unused_result)) clubd_pagewatch_verdict clubd_pagewatch_state(const clubd_pagewatch *watch,
                                                                                  const clubd_pagewatch_ask *ask);
__attribute__((warn_unused_result)) bool clubd_pagewatch_has_try(core_str_t address);
__attribute__((warn_unused_result)) uint64_t clubd_pagewatch_now(const clubd_pagewatch *watch);
__attribute__((warn_unused_result)) clubd_pagewatch_counts clubd_pagewatch_get_counts(const clubd_pagewatch *watch);
__attribute__((warn_unused_result)) uint64_t clubd_pagewatch_selector_touched(const clubd_pagewatch *watch, uint16_t system,
                                                                              uint16_t selector);
__attribute__((warn_unused_result)) bool clubd_pagewatch_kind_touches_page(const clubd_pagewatch *watch, uint16_t system,
                                                                           uint16_t kind, uint16_t page_index);
__attribute__((warn_unused_result)) bool clubd_pagewatch_page_index(const clubd_pagewatch *watch, core_str_t address, uint16_t *index);
__attribute__((warn_unused_result)) uint8_t clubd_pagewatch_page_flags(const clubd_pagewatch *watch, uint16_t page_index);
__attribute__((warn_unused_result)) const char *clubd_pagewatch_verdict_name(clubd_pagewatch_verdict verdict);

#endif
