#include "apps/club/clubd/pagewatch/tests/time_kit.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/store_kit.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evfollow/evfollow.h"

enum {
    TIME_NIGHTS = 6,
    TIME_ADDRESS_BYTES = 96,
    TIME_ARGS_BYTES = 256,
    TIME_STEPS_DRAW = 256,
    TIME_OFF_SYSTEM_ON = 1u << CLUBD_PLAN_SYSTEM_ON,
    TIME_WIDE = 412,
    TIME_LINE = 38,
    TIME_MINUTE_S = 60,
    TIME_HALF_HOUR_S = 1800,
    TIME_DAY_S = 86400,
    TIME_BOUNDARY_PAD_S = 120,
    TIME_POST_NEAR_S = 600,
    TIME_POST_PAST_S = 3600
};

static const char TIME_MORE[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";
static const char *const TIME_NIGHT_NAMES[TIME_NIGHTS] = {
    "Past Room", "Tonight Show", "Tomorrow Set", "Lineup Due Soon", "Next Month", "Next Year"};
static const char *const TIME_NIGHT_DAYS[TIME_NIGHTS] = {
    "2027-01-14", "2027-01-15", "2027-01-16", "2027-01-22", "2027-02-05", "2028-01-05"};

const time_kit_page time_kit_pages[TIME_KIT_PAGES] = {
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

time_kit_state time_kit;
static evfollow time_follower;
static _Alignas(CLUBD_PAGEWATCH_FOLLOW_ALIGN) unsigned char time_follow_buf[CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES];
static keycard_ask time_keys;
static uint32_t time_article;
static char time_address_room[TIME_ADDRESS_BYTES];
static char time_args[TIME_ARGS_BYTES];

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

clubd_pagewatch_world time_kit_world(void) {
    return (clubd_pagewatch_world){.follower = &time_follower,
                                   .plan = clubd_plan_held(), .ports = &clubd_kit_sim.memory.pages.ports,
                                   .keys = &time_keys, .now_utc = time_kit.now,
                                   .off_bits = TIME_OFF_SYSTEM_ON, .has_keys = true};
}

static bool time_club_ready(void) {
    static char lines[1024];
    const char *const parts[] = {TIME_MORE, "KEYSTORE_SOCKET=/made/up/store.sock\nKEYSTORE_ROLE=", made_role,
                                 "\nKEYSTORE_SECRET=", made_secret, "\n", keys_kit_lines};
    core_buf_t buf;
    bool ready;
    if (!core_buf_init(&buf, lines, sizeof lines)) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(&buf, core_str_from_cstr(parts[index]));
    if (core_buf_overflow(&buf) || !time_store_fill()) return false;
    keys_kit_local = &made_sys;
    keys_kit_local_context = &store_kit_made;
    ready = till_kit_club(lines);
    keys_kit_local = NULL;
    keys_kit_local_context = NULL;
    return ready;
}

static bool time_follow_open(void) {
    const evfollow_args args = {.files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA),
                                .name = core_str_from_cstr("events.raw"),
                                .buffer = time_follow_buf, .buffer_bytes = sizeof time_follow_buf};
    return evfollow_open(&time_follower, &args) == EVFOLLOW_OK;
}

bool time_kit_setup(void) {
    clubd_pagewatch_world world;
    time_kit.failed = false;
    time_kit.first_fail[0] = '\0';
    time_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60,
                              .entries = {"telegram-bot-token-test"}, .held = {KEYCARD_HELD_THERE}};
    if (!time_club_ready() || !time_seed_calendar_and_shifts() || !time_seed_posts_and_knowhow()) return false;
    if (!time_follow_open()) return false;
    time_kit.start = (hostsim_wall_ms(&clubd_kit_sim) / 1000 / TIME_MINUTE_S + 1) * TIME_MINUTE_S;
    time_kit.now = time_kit.start;
    world = time_kit_world();
    return clubd_pagewatch_init(&time_kit.watch, &world);
}

const char *time_kit_address_of(const time_kit_page *page) {
    if (!page->uses_article && !page->uses_post) return page->address;
    if (page->uses_article) (void)snprintf(time_address_room, sizeof time_address_room, "/knowhow/%u", time_article);
    if (page->uses_post) (void)snprintf(time_address_room, sizeof time_address_room, "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
    return time_address_room;
}

bool time_kit_draw(const char *address, char out[PAGE_KIT_REPLY_BYTES]) {
    const pageserve_asks *asks = &clubd_blocks_page.asks;
    pageserve_ask ask = {.address = core_str_from_cstr(address),
                         .email = core_str_from_cstr("caller01@example.org"),
                         .person = {.number = TIME_KIT_OWNER, .standing = PAGESERVE_KNOWN},
                         .wide = TIME_WIDE, .line = TIME_LINE, .now_utc = time_kit.now};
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

int64_t time_kit_next_step(int64_t current) {
    int64_t next = current + TIME_HALF_HOUR_S;
    if (time_near_moment(current)) return current + TIME_MINUTE_S;
    for (size_t index = 0; index < sizeof time_moments / sizeof time_moments[0]; index++) {
        int64_t lead = time_moments[index] - TIME_BOUNDARY_PAD_S;
        if (lead > current && lead < next) next = lead;
    }
    return next > time_kit.start + TIME_KIT_SPAN_S ? time_kit.start + TIME_KIT_SPAN_S : next;
}
