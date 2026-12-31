#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/pagewatch/clubd_pagewatch.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/month_kit.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    TIME_PAGES = 17,
    TIME_NIGHTS = 6,
    TIME_ADDRESS_BYTES = 96,
    TIME_ARGS_BYTES = 256,
    TIME_STEPS_DRAW = 256,
    TIME_STEP_KINDS_MAX = 64,
    TIME_EVENT_COUNT = 3,
    TIME_OWNER_PERSON = 1,
    TIME_OFF_SYSTEM_ON = 1u << CLUBD_PLAN_SYSTEM_ON,
    TIME_WIDE = 412,
    TIME_LINE = 38,
    TIME_MINUTE_S = 60,
    TIME_HALF_HOUR_S = 1800,
    TIME_HOUR_S = 3600,
    TIME_DAY_S = 86400,
    TIME_SPAN_S = 26 * 3600,
    TIME_LOCAL_OFFSET_S = 7200,
    TIME_BOUNDARY_PAD_S = 120,
    TIME_POST_NEAR_S = 600,
    TIME_POST_PAST_S = 3600
};

typedef struct time_page {
    const char *name;
    const char *address;
    bool uses_article;
    bool uses_post;
} time_page;

static const char TIME_MORE[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";
static const char *const TIME_NIGHT_NAMES[TIME_NIGHTS] = {
    "Past Room", "Tonight Show", "Tomorrow Set", "Lineup Due Soon", "Next Month", "Next Year"};
static const char *const TIME_NIGHT_DAYS[TIME_NIGHTS] = {
    "2027-01-14", "2027-01-15", "2027-01-16", "2027-01-22", "2027-02-05", "2028-01-05"};

static const time_page time_pages[TIME_PAGES] = {
    {"tonight", "/", false, false},
    {"nights", "/nights", false, false},
    {"night", "/night/2027-01-15", false, false},
    {"shifts", "/shifts", false, false},
    {"bar", "/bar", false, false},
    {"group", "/bar/group/10", false, false},
    {"product", "/bar/101", false, false},
    {"knowhow", "/knowhow", false, false},
    {"article", NULL, true, false},
    {"posts", "/posts", false, false},
    {"post", NULL, false, true},
    {"menu", "/menu", false, false},
    {"money", "/money", false, false},
    {"money_month", "/money/2027-01", false, false},
    {"money_night", "/night/2027-01-15/money", false, false},
    {"sold_night", "/night/2027-01-15/sold", false, false},
    {"system", "/system", false, false},
};

static const int64_t time_moments[] = {
    1800000000,
    1800000600,
    1800001800,
    1800028800,
    1800041400,
    1800050400,
    1800055800,
    1800057600,
    1800075600,
    1800093600
};

static clubd_pagewatch time_watch;
static evfollow time_follower;
static _Alignas(CLUBD_PAGEWATCH_FOLLOW_ALIGN) unsigned char time_follow_buf[CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES];
static keycard_ask time_keys;
static uint32_t time_article;
static int64_t time_start;
static int64_t time_now;
static char time_address_room[TIME_ADDRESS_BYTES];
static char time_args[TIME_ARGS_BYTES];
static char time_before[TIME_PAGES][PAGE_KIT_REPLY_BYTES];
static char time_after[PAGE_KIT_REPLY_BYTES];
static uint32_t time_raw_diffs[TIME_PAGES];
static uint32_t time_body_diffs[TIME_PAGES];
static char time_norm_a[PAGE_KIT_REPLY_BYTES];
static char time_norm_b[PAGE_KIT_REPLY_BYTES];
static bool time_failed;
static char time_first_fail[TIME_ARGS_BYTES];

static bool time_read_hex(const char *mark, char *into, size_t digits) {
    const char *place = strstr(keys_kit_reply, mark);
    size_t skip = strlen(mark);
    if (place == NULL || strspn(place + skip, "0123456789abcdef") < digits) return false;
    memcpy(into, place + skip, digits);
    into[digits] = '\0';
    return true;
}

static bool time_store_fill(void) {
    static const char *const names[MADE_ENTRIES] = {"telegram-bot-token-test", "telegram-bot-token", "telegram-staff-bot-token"};
    made_store_init(&store_kit_made, &clubd_kit_sim.clock);
    for (uint32_t index = 0; index < MADE_ENTRIES; index++) {
        store_kit_made.entries[index] = (made_entry){.path = names[index], .value = keys_kit_first, .version = 1, .there = true};
    }
    return true;
}

static bool time_make_post(uint32_t index, int64_t start_utc) {
    (void)snprintf(time_args, sizeof time_args,
                   "\"action\":\"compose\",\"key\":\"time-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Timed %u.\"",
                   index, (long long)start_utc, index);
    return keys_kit_call("caller01", "posting", time_args) && time_read_hex("post: ", posts_kit_numbers[index], POSTS_KIT_DIGITS);
}

static bool time_seed_calendar_and_shifts(void) {
    keys_kit_sent.days = TIME_NIGHT_DAYS;
    keys_kit_sent.nights = TIME_NIGHT_NAMES;
    keys_kit_sent.events = TIME_NIGHTS;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"")) return false;
    if (hostsim_run_for(&clubd_kit_sim, 30000) != HOSTSIM_RUNNING) return false;
    if (!keys_kit_call("caller01", "shifts",
                       "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000001\",\"position\":\"Bar\",\"person\":1")) return false;
    if (!keys_kit_call("caller01", "shifts",
                       "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000002\",\"position\":\"Bar\",\"person\":1")) return false;
    return keys_kit_call("caller01", "shifts",
                         "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000003\",\"position\":\"Door\",\"person\":1");
}

static bool time_seed_knowhow(void) {
    const knowhow_book *book;
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing\",\"body\":\"Wipe.\"")) return false;
    book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    time_article = book->articles[0].article;
    (void)snprintf(time_args, sizeof time_args, "\"action\":\"require\",\"everyone\":true,\"article\":%u", time_article);
    return keys_kit_call("caller01", "knowhow", time_args) &&
           keys_kit_call("caller01", "pos", "\"action\":\"add_category\",\"name\":\"Ciders\",\"order\":3");
}

static bool time_seed_posts_and_knowhow(void) {
    int64_t base = hostsim_wall_ms(&clubd_kit_sim) / 1000;
    if (!keys_kit_channel_ready()) return false;
    if (!keys_kit_call("caller01", "posting",
                       "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                       "\"dst_start_month\":3,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1")) return false;
    if (!time_make_post(POSTS_KIT_WAITING, base + TIME_POST_NEAR_S)) return false;
    if (!time_make_post(POSTS_KIT_PLANNED, base - TIME_POST_PAST_S)) return false;
    if (!time_make_post(POSTS_KIT_NOT_SENT, base + 3 * TIME_DAY_S) || !store_kit_settle()) return false;
    return time_seed_knowhow();
}

static clubd_pagewatch_world time_world(void) {
    return (clubd_pagewatch_world){.follower = &time_follower,
                                   .plan = clubd_plan_held(), .ports = &clubd_kit_sim.memory.pages.ports,
                                   .keys = &time_keys, .now_utc = time_now,
                                   .off_bits = TIME_OFF_SYSTEM_ON, .has_keys = true};
}

static bool time_setup(void) {
    static char lines[1024];
    const char *const parts[] = {TIME_MORE, "KEYSTORE_SOCKET=/made/up/store.sock\nKEYSTORE_ROLE=", made_role,
                                 "\nKEYSTORE_SECRET=", made_secret, "\n", keys_kit_lines};
    core_buf_t buf;
    bool ready;
    time_failed = false;
    time_first_fail[0] = '\0';
    memset(time_raw_diffs, 0, sizeof time_raw_diffs);
    memset(time_body_diffs, 0, sizeof time_body_diffs);
    time_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60,
                              .entries = {"telegram-bot-token-test"}, .held = {KEYCARD_HELD_THERE}};
    if (!core_buf_init(&buf, lines, sizeof lines)) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(&buf, core_str_from_cstr(parts[index]));
    if (core_buf_overflow(&buf) || !time_store_fill()) return false;
    keys_kit_local = &made_sys;
    keys_kit_local_context = &store_kit_made;
    ready = till_kit_club(lines);
    keys_kit_local = NULL;
    keys_kit_local_context = NULL;
    if (!ready || !time_seed_calendar_and_shifts() || !time_seed_posts_and_knowhow()) return false;
    const evfollow_args args = {.files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA),
                                .name = core_str_from_cstr("events.raw"),
                                .buffer = time_follow_buf, .buffer_bytes = sizeof time_follow_buf};
    if (evfollow_open(&time_follower, &args) != EVFOLLOW_OK) return false;
    time_start = (hostsim_wall_ms(&clubd_kit_sim) / 1000 / TIME_MINUTE_S + 1) * TIME_MINUTE_S;
    time_now = time_start;
    const clubd_pagewatch_world world = time_world();
    return clubd_pagewatch_init(&time_watch, &world);
}

static const char *time_address_of(const time_page *page) {
    if (!page->uses_article && !page->uses_post) return page->address;
    if (page->uses_article) (void)snprintf(time_address_room, sizeof time_address_room, "/knowhow/%u", time_article);
    if (page->uses_post) (void)snprintf(time_address_room, sizeof time_address_room, "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
    return time_address_room;
}

static bool time_draw(const char *address, char out[PAGE_KIT_REPLY_BYTES]) {
    const pageserve_asks *asks = &clubd_blocks_page.asks;
    pageserve_ask ask = {.address = core_str_from_cstr(address),
                         .email = core_str_from_cstr("caller01@example.org"),
                         .person = {.number = TIME_OWNER_PERSON, .standing = PAGESERVE_KNOWN},
                         .wide = TIME_WIDE, .line = TIME_LINE, .now_utc = time_now};
    core_buf_t lines;
    pageserve_step step = PAGESERVE_MORE;
    memset(out, 0, PAGE_KIT_REPLY_BYTES);
    if (!core_buf_init(&lines, out, PAGE_KIT_REPLY_BYTES - 1u)) return false;
    asks->ops->turn_to(asks->context, 0);
    if (!asks->ops->begin(asks->context, &ask)) return false;
    for (uint32_t count = 0; count < TIME_STEPS_DRAW && step == PAGESERVE_MORE; count++) step = asks->ops->step(asks->context, &lines);
    return step == PAGESERVE_DONE;
}

static bool time_near_moment(int64_t moment) {
    for (size_t index = 0; index < sizeof time_moments / sizeof time_moments[0]; index++) {
        int64_t delta = moment - time_moments[index];
        if (delta >= -TIME_BOUNDARY_PAD_S && delta <= TIME_BOUNDARY_PAD_S) return true;
    }
    return false;
}

static int64_t time_next_step(int64_t current) {
    int64_t next = current + TIME_HALF_HOUR_S;
    if (time_near_moment(current)) return current + TIME_MINUTE_S;
    for (size_t index = 0; index < sizeof time_moments / sizeof time_moments[0]; index++) {
        int64_t lead = time_moments[index] - TIME_BOUNDARY_PAD_S;
        if (lead > current && lead < next) next = lead;
    }
    return next > time_start + TIME_SPAN_S ? time_start + TIME_SPAN_S : next;
}

static void time_mask_span(char *text, const char *prefix, size_t digits) {
    char *hit = strstr(text, prefix);
    if (hit == NULL) return;
    hit += strlen(prefix);
    for (size_t idx = 0; idx < digits && hit[idx] != '\0'; idx++) hit[idx] = '0';
}

static bool time_body_differs(const char *before, const char *after) {
    memcpy(time_norm_a, before, sizeof time_norm_a);
    memcpy(time_norm_b, after, sizeof time_norm_b);
    time_mask_span(time_norm_a, "\"as_of\":\"As of ", 5u);
    time_mask_span(time_norm_b, "\"as_of\":\"As of ", 5u);
    time_mask_span(time_norm_a, "\"again\":\"As of ", 5u);
    time_mask_span(time_norm_b, "\"again\":\"As of ", 5u);
    time_mask_span(time_norm_a, "\"now\":\"", 16u);
    time_mask_span(time_norm_b, "\"now\":\"", 16u);
    return strcmp(time_norm_a, time_norm_b) != 0;
}

static bool time_check_step(uint64_t since) {
    for (size_t page = 0; page < TIME_PAGES; page++) {
        const char *address = time_address_of(&time_pages[page]);
        clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_now, .person = TIME_OWNER_PERSON, .by_minute = true};
        clubd_pagewatch_verdict verdict;
        bool differs;
        if (!time_draw(address, time_after)) return false;
        differs = strcmp(time_before[page], time_after) != 0;
        verdict = clubd_pagewatch_state(&time_watch, &ask);
        if (differs) time_raw_diffs[page] += 1u;
        if (differs && time_body_differs(time_before[page], time_after)) time_body_diffs[page] += 1u;
        if (differs && verdict != CLUBD_PAGEWATCH_CHANGED) {
            time_failed = true;
            (void)snprintf(time_first_fail, sizeof time_first_fail, "%s at %lld got=%s",
                           address, (long long)time_now, clubd_pagewatch_verdict_name(verdict));
            return false;
        }
        memcpy(time_before[page], time_after, sizeof time_after);
    }
    return true;
}

static void time_print_counts(uint32_t steps) {
    fprintf(stderr, "pagewatch time: steps=%u start=%lld end=%lld offset_s=%d\n",
            steps, (long long)time_start, (long long)time_now, TIME_LOCAL_OFFSET_S);
    for (size_t page = 0; page < TIME_PAGES; page++) {
        fprintf(stderr, "pagewatch time page %s: raw_diffs=%u body_diffs=%u\n",
                time_pages[page].name, time_raw_diffs[page], time_body_diffs[page]);
    }
}

static void time_draw_initial(ctest_t *test) {
    for (size_t page = 0; page < TIME_PAGES; page++) {
        CHECK(test, time_draw(time_address_of(&time_pages[page]), time_before[page]));
    }
}

static void time_check_all_diffed(ctest_t *test) {
    for (size_t page = 0; page < TIME_PAGES; page++) CHECK(test, time_raw_diffs[page] > 0);
}

static void time_check_hours(ctest_t *test, int64_t from, int64_t until) {
    uint32_t steps = 0;
    CHECK(test, time_setup());
    time_now = time_start + from;
    time_draw_initial(test);
    while (time_now < time_start + until) {
        clubd_pagewatch_world world = time_world();
        CHECK(test, clubd_pagewatch_sync(&time_watch, &world));
        time_now = time_next_step(time_now);
        steps += 1u;
        if (!time_check_step(clubd_pagewatch_now(&time_watch))) break;
    }
    time_print_counts(steps);
    CHECK_EQ_STR(test, time_first_fail, "");
    CHECK(test, !time_failed && time_now >= time_start + until);
    time_check_all_diffed(test);
}

static void t_the_first_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, 0, TIME_SPAN_S / 4);
}

static void t_the_second_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, TIME_SPAN_S / 4, TIME_SPAN_S / 2);
}

static void t_the_third_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, TIME_SPAN_S / 2, TIME_SPAN_S / 4 * 3);
}

static void t_the_last_quarter_never_says_same_after_change(ctest_t *test) {
    time_check_hours(test, TIME_SPAN_S / 4 * 3, TIME_SPAN_S);
}

typedef struct time_event_kind {
    uint16_t system;
    uint16_t kind;
} time_event_kind;

static uint64_t time_prev_seq[CLUB_SYSTEMS];
static time_event_kind time_event_kinds[TIME_STEP_KINDS_MAX];
static uint32_t time_event_kind_count;
static uint64_t time_last_sys_mark;
static uint32_t time_sys_mark_moves;
static uint32_t time_false_events_ok;
static uint32_t time_now_advanced;
static uint32_t time_non_sys_idle_changes;

static bool time_scan_event(void *context, const rawfile_record *record) {
    uint16_t system;
    (void)context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system == 0) return true;
    system = ev_system_place(record->system);
    if (system >= CLUB_SYSTEMS || record->head.seq < time_prev_seq[system]) return true;
    if (time_event_kind_count < TIME_STEP_KINDS_MAX) {
        time_event_kinds[time_event_kind_count++] = (time_event_kind){system, record->head.kind};
    }
    return true;
}

static bool time_event_touches_page(uint16_t page_index) {
    for (uint32_t idx = 0; idx < time_event_kind_count; idx++) {
        if (clubd_pagewatch_kind_touches_page(&time_watch, time_event_kinds[idx].system, time_event_kinds[idx].kind, page_index)) {
            return true;
        }
    }
    return false;
}

static bool time_fire_event(uint32_t slot) {
    if (slot == 0) return keys_kit_call("caller01", "pos", "\"action\":\"update_product\",\"product_id\":\"104\",\"price_cents\":777");
    if (slot == 1) return keys_kit_call("caller01", "recipes", "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":55}]");
    return keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Timed Note\",\"body\":\"Wipe.\"");
}

static bool time_check_event(uint64_t since, uint32_t slot) {
    clubd_pagewatch_world world = time_world();
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) time_prev_seq[system] = evhost_next_seq(&clubd_kit_sim.memory.host, system);
    if (!time_fire_event(slot)) return false;
    time_event_kind_count = 0;
    if (evhost_scan(&clubd_kit_sim.memory.host, time_scan_event, NULL) != EVHOST_OK || time_event_kind_count == 0) return false;
    if (!clubd_pagewatch_sync(&time_watch, &world)) return false;
    for (size_t page = 0; page < TIME_PAGES; page++) {
        const char *address = time_address_of(&time_pages[page]);
        uint16_t page_index = 0;
        clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_now, .person = TIME_OWNER_PERSON, .by_minute = false};
        clubd_pagewatch_verdict want;
        clubd_pagewatch_verdict got;
        if (!clubd_pagewatch_page_index(&time_watch, core_str_from_cstr(address), &page_index)) return false;
        want = time_event_touches_page(page_index) ? CLUBD_PAGEWATCH_CHANGED : CLUBD_PAGEWATCH_SAME;
        got = clubd_pagewatch_state(&time_watch, &ask);
        if (got != want) {
            (void)snprintf(time_first_fail, sizeof time_first_fail, "ev%u %s got=%s want=%s", slot, address,
                           clubd_pagewatch_verdict_name(got), clubd_pagewatch_verdict_name(want));
            time_failed = true;
            return false;
        }
    }
    time_false_events_ok += 1u;
    return true;
}

static bool time_check_idle_step(uint64_t since, int32_t club_day_at_since) {
    int32_t club_day_now = words_shown_day(time_now, VENUE_CALENDAR_UTC_OFFSET_S);
    bool crossed_day = club_day_now != club_day_at_since;
    bool sys_moved = time_watch.system_mark_version > since;
    if (time_watch.last_system_mark != time_last_sys_mark) {
        fprintf(stderr, "pagewatch false: system_mark changed at now=%lld (utc_hour=%lld) old=%llu new=%llu\n",
                (long long)time_now, (long long)(time_now / TIME_HOUR_S),
                (unsigned long long)time_last_sys_mark, (unsigned long long)time_watch.last_system_mark);
        time_last_sys_mark = time_watch.last_system_mark;
        time_sys_mark_moves += 1u;
    }
    for (size_t page = 0; page < TIME_PAGES; page++) {
        const char *address = time_address_of(&time_pages[page]);
        clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_now, .person = TIME_OWNER_PERSON, .by_minute = false};
        clubd_pagewatch_verdict got = clubd_pagewatch_state(&time_watch, &ask);
        clubd_pagewatch_verdict want = crossed_day ? CLUBD_PAGEWATCH_CHANGED : CLUBD_PAGEWATCH_SAME;
        bool is_sys = strcmp(time_pages[page].name, "system") == 0;
        if (got != want && (!is_sys || !sys_moved)) {
            if (!is_sys) time_non_sys_idle_changes += 1u;
            (void)snprintf(time_first_fail, sizeof time_first_fail, "idle %s at %lld got=%s want=%s",
                           address, (long long)time_now, clubd_pagewatch_verdict_name(got), clubd_pagewatch_verdict_name(want));
            time_failed = true;
            return false;
        }
    }
    return true;
}

typedef struct time_false_walk {
    uint64_t since;
    int32_t club_day;
    uint32_t steps;
    uint32_t day_changes;
    uint32_t next_event;
} time_false_walk;

static bool time_false_step(ctest_t *test, time_false_walk *walk) {
    clubd_pagewatch_world world;
    int32_t day_now;
    time_now = time_next_step(time_now);
    world = time_world();
    CHECK(test, clubd_pagewatch_sync(&time_watch, &world));
    if (clubd_pagewatch_now(&time_watch) > walk->since) time_now_advanced += 1u;
    walk->steps += 1u;
    if (!time_check_idle_step(walk->since, walk->club_day)) return false;
    if (time_watch.system_mark_version > walk->since) walk->since = clubd_pagewatch_now(&time_watch);
    day_now = words_shown_day(time_now, VENUE_CALENDAR_UTC_OFFSET_S);
    if (day_now != walk->club_day) {
        walk->day_changes += 1u;
        walk->since = clubd_pagewatch_now(&time_watch);
        walk->club_day = day_now;
        return true;
    }
    if (walk->next_event < TIME_EVENT_COUNT && walk->steps == 10u + walk->next_event * 30u) {
        if (!time_check_event(walk->since, walk->next_event)) return false;
        walk->next_event += 1u;
        walk->since = clubd_pagewatch_now(&time_watch);
    }
    return true;
}

static void t_twenty_six_hours_by_minute_false(ctest_t *test) {
    time_false_walk walk = {0};
    time_sys_mark_moves = 0;
    time_false_events_ok = 0;
    time_now_advanced = 0;
    time_non_sys_idle_changes = 0;
    CHECK(test, time_setup());
    walk.since = clubd_pagewatch_now(&time_watch);
    time_last_sys_mark = time_watch.last_system_mark;
    walk.club_day = words_shown_day(time_now, VENUE_CALENDAR_UTC_OFFSET_S);
    while (time_now < time_start + TIME_SPAN_S) {
        if (!time_false_step(test, &walk)) break;
    }
    fprintf(stderr, "pagewatch time false: steps=%u now_advanced=%u day_changes=%u events_ok=%u sys_mark_moves=%u non_sys_idle=%u\n",
            walk.steps, time_now_advanced, walk.day_changes, time_false_events_ok, time_sys_mark_moves, time_non_sys_idle_changes);
    CHECK_EQ_STR(test, time_first_fail, "");
    CHECK(test, !time_failed && time_now_advanced > 0 && walk.day_changes == 1u && time_false_events_ok == TIME_EVENT_COUNT);
    CHECK_EQ_U64(test, time_non_sys_idle_changes, 0);
}

CTEST_SUITE("clubd_pagewatch_time",
            {"the_first_quarter_never_says_same_after_change", t_the_first_quarter_never_says_same_after_change},
            {"the_second_quarter_never_says_same_after_change", t_the_second_quarter_never_says_same_after_change},
            {"the_third_quarter_never_says_same_after_change", t_the_third_quarter_never_says_same_after_change},
            {"the_last_quarter_never_says_same_after_change", t_the_last_quarter_never_says_same_after_change},
            {"twenty_six_hours_by_minute_false", t_twenty_six_hours_by_minute_false})
