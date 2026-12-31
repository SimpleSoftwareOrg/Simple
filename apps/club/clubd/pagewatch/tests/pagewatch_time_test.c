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

enum {
    TIME_PAGES = 17,
    TIME_NIGHTS = 6,
    TIME_ADDRESS_BYTES = 96,
    TIME_ARGS_BYTES = 256,
    TIME_STEPS_DRAW = 256,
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
    return (clubd_pagewatch_world){.host = &clubd_kit_sim.memory.host, .follower = &time_follower,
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
    if (page->uses_article) {
        (void)snprintf(time_address_room, sizeof time_address_room, "/knowhow/%u", time_article);
        return time_address_room;
    }
    if (page->uses_post) {
        (void)snprintf(time_address_room, sizeof time_address_room, "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
        return time_address_room;
    }
    return page->address;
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
    asks->turn_to(asks->context, 0);
    if (!asks->begin(asks->context, &ask)) return false;
    for (uint32_t count = 0; count < TIME_STEPS_DRAW && step == PAGESERVE_MORE; count++) step = asks->step(asks->context, &lines);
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
        clubd_pagewatch_ask ask = {.host = &clubd_kit_sim.memory.host, .ports = &clubd_kit_sim.memory.pages.ports,
                                   .address = core_str_from_cstr(address), .since = since,
                                   .now_utc = time_now, .person = TIME_OWNER_PERSON};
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

static void t_twenty_six_hours_never_say_same_after_change(ctest_t *test) {
    uint32_t steps = 0;
    CHECK(test, time_setup());
    time_draw_initial(test);
    while (time_now < time_start + TIME_SPAN_S) {
        clubd_pagewatch_world world = time_world();
        uint64_t since;
        CHECK(test, clubd_pagewatch_sync(&time_watch, &world));
        since = clubd_pagewatch_now(&time_watch);
        time_now = time_next_step(time_now);
        steps += 1u;
        if (!time_check_step(since)) break;
    }
    time_print_counts(steps);
    CHECK_EQ_STR(test, time_first_fail, "");
    CHECK(test, !time_failed);
    CHECK(test, time_now >= time_start + TIME_SPAN_S);
    time_check_all_diffed(test);
}

CTEST_SUITE("clubd_pagewatch_time",
            {"twenty_six_hours_never_say_same_after_change", t_twenty_six_hours_never_say_same_after_change})
