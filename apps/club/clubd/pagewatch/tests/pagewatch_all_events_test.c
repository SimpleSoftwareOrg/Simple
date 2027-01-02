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
#include "lib/base/core/narrow.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    ALL_PAGES = 18, ALL_ADDRESS_BYTES = 96, ALL_ARGS_BYTES = 256, ALL_STEPS = 256, ALL_SYNC_MS = 30000,
    ALL_OWNER_PERSON = 1, ALL_STEP_KINDS_MAX = 512, ALL_OFF_SYSTEM_ON = 1u << CLUBD_PLAN_SYSTEM_ON,
    ALL_WIDE = 412, ALL_LINE = 38, ALL_MINUTE_S = 60, ALL_SECONDS_IN_DAY = 86400
};

typedef bool (*all_op_fn)(void);

typedef struct all_op {
    const char *name;
    all_op_fn run;
} all_op;

typedef struct all_page {
    const char *name;
    const char *address;
    bool uses_article;
    bool uses_post;
} all_page;

typedef struct all_kind_info {
    uint16_t system;
    uint16_t kind;
    const char *name;
    uint16_t fold_count;
    bool stored;
    uint8_t reserved;
    uint32_t false_changed;
} all_kind_info;

typedef struct all_step_kind {
    uint16_t system;
    uint16_t kind;
} all_step_kind;

static const char ALL_MORE[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\n";
static const char *const ALL_NIGHTS_A[] = {
    "Masks and Mirrors", "Velvet Saturday", "Slow Music", "Paper Lanterns", "The Quiet Room", "Winter Garden", "Red Thread"};
static const char *const ALL_NIGHTS_B[] = {
    "Masks Renamed", "Velvet Renamed", "Slow Renamed", "Paper Lanterns", "The Quiet Room", "Winter Garden", "Red Thread"};

static const all_page all_pages[ALL_PAGES] = {
    {"tonight", "/", false, false}, {"nights", "/nights", false, false},
    {"night", "/night/2027-01-13", false, false}, {"shifts", "/shifts", false, false},
    {"bar", "/bar", false, false}, {"group", "/bar/group/10", false, false},
    {"product", "/bar/101", false, false}, {"knowhow", "/knowhow", false, false},
    {"article", NULL, true, false}, {"posts", "/posts", false, false},
    {"post", NULL, false, true}, {"menu", "/menu", false, false},
    {"money", "/money", false, false}, {"money_month", "/money/2027-01", false, false},
    {"money_gaps", "/money/2027-01/gaps", false, false},
    {"money_night", "/night/2027-01-13/money", false, false}, {"sold_night", "/night/2027-01-13/sold", false, false},
    {"system", "/system", false, false},
};

static clubd_pagewatch all_watch;
static evfollow all_follower;
static _Alignas(CLUBD_PAGEWATCH_FOLLOW_ALIGN) unsigned char all_follow_buf[CLUBD_PAGEWATCH_FOLLOW_BUFFER_BYTES];
static keycard_ask all_keys;
static uint32_t all_article;
static int64_t all_now;
static uint32_t all_seq;
static uint32_t all_nights_turn;
static char all_address_room[ALL_ADDRESS_BYTES];
static char all_args[ALL_ARGS_BYTES];
static char all_before[ALL_PAGES][PAGE_KIT_REPLY_BYTES];
static char all_after[PAGE_KIT_REPLY_BYTES];
static all_kind_info all_kinds[CLUBD_PAGEWATCH_KINDS_MAX];
static uint32_t all_kind_count;
static uint64_t all_prev_seq[CLUB_SYSTEMS];
static all_step_kind all_step_kinds[ALL_STEP_KINDS_MAX];
static uint32_t all_step_kind_count;
static bool all_diff_failed;
static char all_first_fail[ALL_ARGS_BYTES];

static bool all_read_hex(const char *mark, char *into, size_t digits) {
    const char *place = strstr(keys_kit_reply, mark);
    size_t skip = strlen(mark);
    if (place == NULL || strspn(place + skip, "0123456789abcdef") < digits) return false;
    memcpy(into, place + skip, digits);
    into[digits] = '\0';
    return true;
}

static bool all_op_clock_tick(void) {
    uint64_t before = evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY);
    clock_tick tick = {.at_s = (uint32_t)all_now, .asked_s = (uint32_t)all_now};
    evhost_input input = {.system = CLUB_MONEY, .kind = MONEY_CLOCK_TICK, .len = sizeof tick, .payload = &tick};
    evhost_ran ran = {0};
    return evhost_push(&clubd_kit_sim.memory.host, &input) == EVHOST_OK &&
           evhost_run(&clubd_kit_sim.memory.host, &ran) == EVHOST_OK &&
           evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_MONEY) > before;
}

static bool all_op_people(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"add\",\"name\":\"Guest %u\",\"email\":\"guest%u@example.org\"",
                   all_seq, all_seq);
    return keys_kit_call("caller01", "people", all_args);
}

static bool all_op_people_rename(void) {
    return keys_kit_call("caller01", "people", "\"action\":\"update\",\"person\":2,\"name\":\"Bar Renamed\"");
}

static bool all_op_sync(void) {
    all_nights_turn ^= 1u;
    keys_kit_sent.nights = all_nights_turn != 0 ? ALL_NIGHTS_B : ALL_NIGHTS_A;
    keys_kit_sent.events = 7;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, ALL_SYNC_MS) == HOSTSIM_RUNNING;
}

static bool all_op_shift_add(void) {
    return keys_kit_call("caller01", "shifts",
                         "\"action\":\"add\",\"event_id\":\"e1000000-0000-0000-0000-000000000001\",\"position\":\"Bar\",\"person\":1");
}

static bool all_op_pos_category(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"add_category\",\"name\":\"Soda %u\",\"order\":4", all_seq);
    return keys_kit_call("caller01", "pos", all_args);
}

static bool all_op_pos_product_add(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"add_product\",\"name\":\"Drink %u\",\"category\":\"10\",\"price_cents\":600",
                   all_seq);
    return keys_kit_call("caller01", "pos", all_args);
}

static bool all_op_pos_product_update(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"update_product\",\"product_id\":\"101\",\"price_cents\":%u", 700u + all_seq);
    return keys_kit_call("caller01", "pos", all_args);
}

static bool all_op_money_income(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"set_income\",\"date\":\"2027-01-13\",\"bar\":%u,\"door\":0", 12000u + all_seq);
    return month_kit_call("money", all_args);
}

static bool all_op_money_vat(void) {
    return month_kit_call("money", "\"action\":\"set_income_vat\",\"from\":\"2026-01-01\",\"bar_vat\":20,\"door_vat\":20");
}

static bool all_op_supply(void) {
    if (!month_kit_call("supply", "\"action\":\"set_supplier\",\"eik\":\"123456786\",\"name\":\"Invented Drinks\"")) return false;
    if (!month_kit_call("supply", "\"action\":\"set_article\",\"supplier\":\"123456786\",\"code\":\"GIN\",\"name\":\"House gin\",\"unit\":\"ml\","
                                  "\"pack\":700,\"stock\":\"501\"")) return false;
    return month_kit_call("supply", "\"action\":\"submit_prices\",\"supplier\":\"123456786\",\"effective\":\"2026-01-01\","
                                   "\"rows\":[{\"code\":\"GIN\",\"net_price\":\"14.70\",\"vat_percent\":20}]");
}

static bool all_op_recipe(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"set\",\"product\":\"101\",\"components\":[{\"stock\":\"501\",\"amount\":%u}]",
                   50u + all_seq);
    return keys_kit_call("caller01", "recipes", all_args);
}

static bool all_op_knowhow_create(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"create\",\"title\":\"Note %u\",\"body\":\"Body %u.\"", all_seq, all_seq);
    return keys_kit_call("caller01", "knowhow", all_args);
}

static bool all_op_knowhow_require(void) {
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count == 0) return false;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"require\",\"everyone\":true,\"article\":%u",
                   book->articles[book->count - 1u].article);
    return keys_kit_call("caller01", "knowhow", all_args);
}

static bool all_op_knowhow_read(void) {
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"read\",\"article\":%u,\"version\":1", all_article);
    return keys_kit_call("caller01", "knowhow", all_args);
}

static bool all_op_posting_compose(void) {
    char post_id[POSTS_KIT_DIGITS + 1];
    all_seq++;
    (void)snprintf(all_args, sizeof all_args,
                   "\"action\":\"compose\",\"key\":\"all-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Post %u.\"",
                   all_seq, (long long)(all_now + 3 * ALL_SECONDS_IN_DAY), all_seq);
    return keys_kit_call("caller01", "posting", all_args) && all_read_hex("post: ", post_id, POSTS_KIT_DIGITS);
}

static bool all_op_posting_edit(void) {
    all_seq++;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"Edited %u.\"",
                   posts_kit_numbers[POSTS_KIT_WAITING], all_seq);
    return keys_kit_call("caller01", "posting", all_args);
}

static bool all_op_posting_editors(void) {
    return keys_kit_call("caller01", "posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2");
}

static const all_op all_ops[] = {
    {"money.clock_tick", all_op_clock_tick}, {"people.add", all_op_people},
    {"people.update", all_op_people_rename}, {"sync.run", all_op_sync},
    {"shifts.add", all_op_shift_add}, {"pos.add_category", all_op_pos_category},
    {"pos.add_product", all_op_pos_product_add}, {"pos.update_product", all_op_pos_product_update},
    {"money.set_income", all_op_money_income}, {"money.set_income_vat", all_op_money_vat},
    {"supply.prices", all_op_supply}, {"recipes.set", all_op_recipe},
    {"knowhow.create", all_op_knowhow_create}, {"knowhow.require", all_op_knowhow_require},
    {"knowhow.read", all_op_knowhow_read}, {"posting.compose", all_op_posting_compose},
    {"posting.edit", all_op_posting_edit}, {"posting.editors_set", all_op_posting_editors},
};

static bool all_store_fill(void) {
    static const char *const names[MADE_ENTRIES] = {"telegram-bot-token-test", "telegram-bot-token", "telegram-staff-bot-token"};
    made_store_init(&store_kit_made, &clubd_kit_sim.clock);
    for (uint32_t index = 0; index < MADE_ENTRIES; index++) {
        store_kit_made.entries[index] = (made_entry){.path = names[index], .value = keys_kit_first, .version = 1, .there = true};
    }
    return true;
}

static bool all_make_post(uint32_t index) {
    (void)snprintf(all_args, sizeof all_args,
                   "\"action\":\"compose\",\"key\":\"seed-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"Seed %u.\"",
                   index, (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000 + (long long)(index + 3u) * ALL_SECONDS_IN_DAY), index);
    return keys_kit_call("caller01", "posting", all_args) && all_read_hex("post: ", posts_kit_numbers[index], POSTS_KIT_DIGITS);
}

static bool all_seed(void) {
    const knowhow_book *book;
    if (!keys_kit_channel_ready()) return false;
    if (!keys_kit_call("caller01", "posting", "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                                                "\"dst_start_month\":3,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1")) {
        return false;
    }
    if (!all_make_post(POSTS_KIT_WAITING) || !store_kit_settle()) return false;
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing\",\"body\":\"Wipe.\"")) return false;
    book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    all_article = book->articles[0].article;
    (void)snprintf(all_args, sizeof all_args, "\"action\":\"require\",\"everyone\":true,\"article\":%u", all_article);
    return keys_kit_call("caller01", "knowhow", all_args) &&
           keys_kit_call("caller01", "pos", "\"action\":\"add_category\",\"name\":\"Ciders\",\"order\":3");
}

static clubd_pagewatch_world all_world(void) {
    return (clubd_pagewatch_world){.follower = &all_follower,
                                   .plan = clubd_plan_held(), .ports = &clubd_kit_sim.memory.pages.ports,
                                   .keys = &all_keys, .now_utc = all_now,
                                   .off_bits = ALL_OFF_SYSTEM_ON, .has_keys = true};
}

static bool all_open_follow(void) {
    const evfollow_args args = {.files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA),
                                .name = core_str_from_cstr("events.raw"),
                                .buffer = all_follow_buf, .buffer_bytes = sizeof all_follow_buf};
    return evfollow_open(&all_follower, &args) == EVFOLLOW_OK;
}

static bool all_club(void) {
    static char lines[1024];
    const char *const parts[] = {ALL_MORE, "KEYSTORE_SOCKET=/made/up/store.sock\nKEYSTORE_ROLE=", made_role,
                                 "\nKEYSTORE_SECRET=", made_secret, "\n", keys_kit_lines};
    core_buf_t buf;
    bool ready;
    clubd_pagewatch_world world;
    all_seq = 0;
    all_nights_turn = 0;
    all_diff_failed = false;
    all_first_fail[0] = '\0';
    all_keys = (keycard_ask){.linked = true, .state = KEYCARD_OPEN, .late_limit_s = 60,
                             .entries = {"telegram-bot-token-test"}, .held = {KEYCARD_HELD_THERE}};
    if (!core_buf_init(&buf, lines, sizeof lines)) return false;
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) core_buf_put_str(&buf, core_str_from_cstr(parts[index]));
    if (core_buf_overflow(&buf) || !all_store_fill()) return false;
    keys_kit_local = &made_sys;
    keys_kit_local_context = &store_kit_made;
    ready = till_kit_club(lines);
    keys_kit_local = NULL;
    keys_kit_local_context = NULL;
    if (!ready || !all_seed() || !all_open_follow()) return false;
    all_now = hostsim_wall_ms(&clubd_kit_sim) / 1000;
    world = all_world();
    return clubd_pagewatch_init(&all_watch, &world);
}

static void all_collect_scope(const evplan *plan, uint16_t system, uint16_t scope) {
    const evplan_system *layout = &plan->systems[system];
    for (uint16_t index = 0; index < layout->scope_entries[scope]; index++) {
        uint16_t kind = core_at_most_u16((uint32_t)scope * EV_SCOPE_KINDS + index, UINT16_MAX);
        const evplan_kind *row = evplan_kind_of(plan, system, kind);
        if (all_kind_count >= CLUBD_PAGEWATCH_KINDS_MAX || row == NULL) return;
        all_kinds[all_kind_count] = (all_kind_info){
            .system = system, .kind = kind,
            .name = row->entry != NULL ? row->entry->name : "unnamed",
            .fold_count = row->fold_count};
        all_kind_count++;
    }
}

static void all_collect_declared_kinds(void) {
    const evplan *plan = &clubd_kit_sim.memory.host.plan;
    all_kind_count = 0;
    for (uint16_t system = 0; system < evplan_system_count(plan); system++) {
        for (uint16_t scope = 0; scope < EV_SCOPE_COUNT; scope++) {
            all_collect_scope(plan, system, scope);
        }
    }
}

static uint32_t all_find_kind(uint16_t system, uint16_t kind) {
    for (uint32_t index = 0; index < all_kind_count; index++) {
        if (all_kinds[index].system == system && all_kinds[index].kind == kind) return index;
    }
    return UINT32_MAX;
}

static bool all_scan_new(void *context, const rawfile_record *record) {
    uint16_t system;
    uint32_t row;
    (void)context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    if (record->system == 0) return true;
    system = ev_system_place(record->system);
    if (system >= CLUB_SYSTEMS || record->head.seq < all_prev_seq[system]) return true;
    row = all_find_kind(system, record->head.kind);
    if (row != UINT32_MAX) all_kinds[row].stored = true;
    if (all_step_kind_count < ALL_STEP_KINDS_MAX) {
        all_step_kinds[all_step_kind_count] = (all_step_kind){.system = system, .kind = record->head.kind};
        all_step_kind_count++;
    }
    return true;
}

static const char *all_address_of(const all_page *page) {
    if (page->uses_article) {
        (void)snprintf(all_address_room, sizeof all_address_room, "/knowhow/%u", all_article);
        return all_address_room;
    }
    if (page->uses_post) {
        (void)snprintf(all_address_room, sizeof all_address_room, "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
        return all_address_room;
    }
    return page->address;
}

static bool all_draw(const char *address, char out[PAGE_KIT_REPLY_BYTES]) {
    const pageserve_asks *asks = &clubd_blocks_page.asks;
    pageserve_ask ask = {.address = core_str_from_cstr(address),
                         .email = core_str_from_cstr("caller01@example.org"),
                         .person = {.number = ALL_OWNER_PERSON, .standing = PAGESERVE_KNOWN},
                         .wide = ALL_WIDE,
                         .line = ALL_LINE,
                         .now_utc = all_now};
    core_buf_t lines;
    pageserve_step step = PAGESERVE_MORE;
    memset(out, 0, PAGE_KIT_REPLY_BYTES);
    if (!core_buf_init(&lines, out, PAGE_KIT_REPLY_BYTES - 1u)) return false;
    asks->ops->turn_to(asks->context, 0);
    if (!asks->ops->begin(asks->context, &ask)) return false;
    for (uint32_t count = 0; count < ALL_STEPS && step == PAGESERVE_MORE; count++) step = asks->ops->step(asks->context, &lines);
    return step == PAGESERVE_DONE;
}

static void all_count_false(uint16_t page_index) {
    for (uint32_t index = 0; index < all_step_kind_count; index++) {
        uint16_t system = all_step_kinds[index].system;
        uint16_t kind = all_step_kinds[index].kind;
        uint32_t row;
        if (!clubd_pagewatch_kind_touches_page(&all_watch, system, kind, page_index)) continue;
        row = all_find_kind(system, kind);
        if (row != UINT32_MAX) all_kinds[row].false_changed++;
    }
}

static clubd_pagewatch_verdict all_state_a_minute_later(clubd_pagewatch_ask ask) {
    static clubd_pagewatch later;
    clubd_pagewatch_world world = all_world();
    later = all_watch;
    world.now_utc += ALL_MINUTE_S;
    ask.now_utc = world.now_utc;
    return clubd_pagewatch_sync(&later, &world) ? clubd_pagewatch_state(&later, &ask) : CLUBD_PAGEWATCH_SAME;
}

static bool all_check_mode(const all_op *operation, size_t page_slot, uint64_t since, bool by_minute) {
    const char *address = all_address_of(&all_pages[page_slot]);
    uint16_t page_index = 0;
    clubd_pagewatch_ask ask = {.ports = &clubd_kit_sim.memory.pages.ports,
                               .address = core_str_from_cstr(address), .since = since, .now_utc = all_now,
                               .person = ALL_OWNER_PERSON, .by_minute = by_minute};
    clubd_pagewatch_verdict verdict;
    bool differs = strcmp(all_before[page_slot], all_after) != 0;
    if (!clubd_pagewatch_page_index(&all_watch, core_str_from_cstr(address), &page_index)) return false;
    verdict = clubd_pagewatch_state(&all_watch, &ask);
    if (!by_minute && strcmp(address, "/system") == 0) verdict = all_state_a_minute_later(ask);
    if (differs && verdict != CLUBD_PAGEWATCH_CHANGED) {
        all_diff_failed = true;
        (void)snprintf(all_first_fail, sizeof all_first_fail, "%s:%s:%s:m=%d", operation->name,
                       all_pages[page_slot].name, clubd_pagewatch_verdict_name(verdict), by_minute ? 1 : 0);
        return false;
    }
    if (!differs && verdict == CLUBD_PAGEWATCH_CHANGED && by_minute) all_count_false(page_index);
    return true;
}

static bool all_check_page(const all_op *operation, size_t page_slot, uint64_t since) {
    if (!all_draw(all_address_of(&all_pages[page_slot]), all_after)) return false;
    return all_check_mode(operation, page_slot, since, true) && all_check_mode(operation, page_slot, since, false);
}

static bool all_run_op(const all_op *operation) {
    clubd_pagewatch_world world = all_world();
    uint64_t since;
    if (!clubd_pagewatch_sync(&all_watch, &world)) return false;
    since = clubd_pagewatch_now(&all_watch);
    for (uint16_t system = 0; system < CLUB_SYSTEMS; system++) {
        all_prev_seq[system] = evhost_next_seq(&clubd_kit_sim.memory.host, system);
    }
    for (size_t page = 0; page < ALL_PAGES; page++) {
        if (!all_draw(all_address_of(&all_pages[page]), all_before[page])) return false;
    }
    if (!operation->run()) return false;
    all_step_kind_count = 0;
    if (evhost_scan(&clubd_kit_sim.memory.host, all_scan_new, NULL) != EVHOST_OK) return false;
    if (!clubd_pagewatch_sync(&all_watch, &world)) return false;
    for (size_t page = 0; page < ALL_PAGES; page++) {
        if (!all_check_page(operation, page, since)) return false;
    }
    return true;
}

static void all_print_report(void) {
    uint32_t stored = 0;
    uint32_t folds_total = 0;
    uint32_t folds_stored = 0;
    for (uint32_t index = 0; index < all_kind_count; index++) {
        if (all_kinds[index].stored) stored++;
        if (all_kinds[index].fold_count > 0) {
            folds_total++;
            if (all_kinds[index].stored) folds_stored++;
        }
    }
    fprintf(stderr, "pagewatch all_events: declared=%u stored=%u fold_kinds=%u fold_stored=%u\n",
            all_kind_count, stored, folds_total, folds_stored);
    for (uint32_t index = 0; index < all_kind_count; index++) {
        if (all_kinds[index].false_changed == 0) continue;
        fprintf(stderr, "false_changed sys=%u kind=%u %s count=%u\n",
                all_kinds[index].system, all_kinds[index].kind, all_kinds[index].name, all_kinds[index].false_changed);
    }
}

static void t_all_standard_pages_match_table(ctest_t *test) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t count = 0;
    for (uint32_t index = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, index, &name, &text); index++) {
        bool found = false;
        for (size_t slot = 0; slot < ALL_PAGES; slot++) {
            if (core_str_eq(name, core_str_from_cstr(all_pages[slot].name))) found = true;
        }
        CHECK(test, found);
        count++;
    }
    CHECK_EQ_U64(test, count, ALL_PAGES);
}

static void t_operations_across_all_pages_never_miss_a_change(ctest_t *test) {
    CHECK(test, all_club());
    all_collect_declared_kinds();
    memset(all_prev_seq, 0, sizeof all_prev_seq);
    CHECK_EQ_U64(test, evhost_scan(&clubd_kit_sim.memory.host, all_scan_new, NULL), EVHOST_OK);
    for (size_t index = 0; index < sizeof all_ops / sizeof all_ops[0]; index++) {
        CHECK(test, all_run_op(&all_ops[index]));
        if (all_diff_failed) CHECK_EQ_STR(test, all_first_fail, "");
    }
    all_print_report();
}

CTEST_SUITE("clubd_pagewatch_all_events",
            {"all_standard_pages_match_table", t_all_standard_pages_match_table},
            {"operations_across_all_pages_never_miss_a_change", t_operations_across_all_pages_never_miss_a_change})
