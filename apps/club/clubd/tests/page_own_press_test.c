#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press/clubd_press_desk.h"
#include "apps/club/clubd/press_ends/press_ends.h"
#include "apps/club/clubd/tests/line_kit.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/system/front_press.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { OWN_PAGES = 23, OWN_WIDTHS = 2, OWN_EVENTS = 8, OWN_STEPS = 256, OWN_TEXT_BYTES = 1024, OWN_HTTP_BYTES = 4096, OWN_SYNC_MS = 30000 };
enum { OWN_ANSWER_MS = 5000, OWN_LINE = 38, OWN_HEAD_ID = 27, OWN_DAY_BYTES = 10, OWN_DAY_S = 86400, OWN_MOMENTS = 3 };
enum { OWN_MOST_SAID = 4096, OWN_LOT = 12, OWN_LINE_MS = 1000, OWN_SYSTEM = 17, OWN_PART = 4 };

typedef struct own_press {
    const char *deed;
    const char *(*body)(void);
    bool asked;
} own_press;

static const char OWN_LINES[] = "PAGE_BLOCKS=on\nPAGE_OFF=system-on\nPAGE_PRESS=knowhow,posting,money,sales,screens\n";
static const char *const own_days[OWN_EVENTS] = {"2027-01-13", "2027-01-14", "2027-01-15", "2027-01-16",
                                                 "2026-06-06", "2026-06-07", "2026-06-13", "2026-06-14"};
static const char *const own_nights[OWN_EVENTS] = {"Masks and Mirrors", "Velvet Saturday", "Slow Music", "Paper Lanterns",
                                                   "June One", "June Two", "June Three", "June Four"};
static const uint16_t own_wide[OWN_WIDTHS] = {412, 1200};
static const uint32_t own_moments[OWN_MOMENTS] = {0, 300, 120000};

static const char *const own_names[OWN_PAGES] = {
    "tonight", "nights", "night", "shifts", "bar", "group", "product", "knowhow", "article", "posts", "post", "menu", "money", "money_month", "money_gaps",
    "money_night", "sold_night", "system", "night", "money_night", "sold_night", "money_month", "money_gaps"};
static char own_addresses[OWN_PAGES][64] = {
    "/", "/nights", "/night/2027-01-13", "/shifts", "/bar", "/bar/group/10", "/bar/101", "/knowhow", "", "/posts", "", "/menu", "/money", "/money/2027-01",
    "/money/2027-01/gaps", "/night/2027-01-13/money", "/night/2027-01-13/sold", "/system", "/night/2026-06-06", "/night/2026-06-06/money",
    "/night/2026-06-06/sold", "/money/2026-06", "/money/2026-06/gaps"};

static char own_before[OWN_PAGES][OWN_WIDTHS][PAGE_KIT_REPLY_BYTES];
static char own_at_end[OWN_PAGES][OWN_WIDTHS][PAGE_KIT_REPLY_BYTES];
static bool own_ended;
static char own_now_text[PAGE_KIT_REPLY_BYTES];
static uint64_t own_marks[OWN_PAGES];
static char own_body[PAGESERVE_PRESS_BODY_MAX];
static char own_arguments[OWN_TEXT_BYTES];
static char own_http[OWN_HTTP_BYTES];
static char own_head[OWN_HEAD_ID + 1];
static char own_said[OWN_MOST_SAID];
static int64_t own_now;
static uint32_t own_article;
static uint32_t own_turn;
static bool own_changed[OWN_PAGES];
static bool own_named[OWN_PAGES];
static char own_list[OWN_HTTP_BYTES];
static char own_heard[LINE_KIT_HEARD_BYTES];
static uint32_t own_number;

static void own_say(const char *press, uint32_t page, uint32_t moment, const char *what) {
    const size_t used = strlen(own_said);
    (void)snprintf(own_said + used, sizeof own_said - used, "%s %s +%u ms: %s; ", press, own_addresses[page], own_moments[moment], what);
}

static bool own_draw(uint32_t page, uint16_t wide, char out[PAGE_KIT_REPLY_BYTES]) {
    const pageserve_asks *asks = &clubd_kit_sim.memory.pages.page->asks;
    const pageserve_ask ask = {.address = core_str_from_cstr(own_addresses[page]), .email = core_str_from_cstr("caller01@example.org"),
                               .person = {.number = 1, .standing = PAGESERVE_KNOWN}, .wide = wide, .line = OWN_LINE, .now_utc = own_now};
    pageserve_step step = PAGESERVE_MORE;
    core_buf_t lines;
    memset(out, 0, PAGE_KIT_REPLY_BYTES);
    if (!core_buf_init(&lines, out, PAGE_KIT_REPLY_BYTES - 1u)) return false;
    asks->ops->turn_to(asks->context, 0);
    if (!asks->ops->begin(asks->context, &ask)) return false;
    for (uint32_t count = 0; count < OWN_STEPS && step == PAGESERVE_MORE; count++) step = asks->ops->step(asks->context, &lines);
    char *live = strstr(out, "\"live\":\"");
    if (live != NULL) memset(live, ' ', strcspn(live, ","));
    return step == PAGESERVE_DONE;
}

static pageline_state own_line_says(uint32_t page) {
    const pageline_asks *asks = &clubd_kit_sim.memory.pageline.server.config.asks;
    const pageline_person person = {.number = 1, .standing = PAGELINE_KNOWN};
    return asks->ops->state(asks->context, person, core_str_from_cstr(own_addresses[page]), own_marks[page]);
}

static bool own_keep_all(void) {
    const pageline_asks *asks = &clubd_kit_sim.memory.pageline.server.config.asks;
    memset(own_changed, 0, sizeof own_changed);
    for (uint32_t page = 0; page < OWN_PAGES; page++) {
        own_marks[page] = asks->ops->mark(asks->context);
        if (own_marks[page] == 0) return false;
        for (uint32_t width = 0; width < OWN_WIDTHS; width++) {
            if (!own_draw(page, own_wide[width], own_before[page][width])) return false;
        }
    }
    return true;
}

static bool own_is_late(const char *text) {
    return strstr(text, "\"late\":true") != NULL;
}

static bool own_look_at_all(const char *press, uint32_t moment) {
    for (uint32_t page = 0; page < OWN_PAGES; page++) {
        const pageline_state state = own_line_says(page);
        for (uint32_t width = 0; width < OWN_WIDTHS; width++) {
            if (!own_draw(page, own_wide[width], own_now_text)) return false;
            if (strcmp(own_before[page][width], own_now_text) == 0) continue;
            own_changed[page] = true;
            if (state != PAGELINE_PAGE_CHANGED && !own_is_late(own_now_text)) own_say(press, page, moment, width == 0 ? "not named" : "not named, wide");
        }
    }
    return true;
}

static bool own_press_ended(const char *body) {
    const char *number = strstr(body, "\"number\":\"");
    if (number == NULL) number = strstr(body, "{\"yes\":\"");
    if (number == NULL) return false;
    const core_str_t signs = core_str_from_cstr(strchr(number, ':') + sizeof ":\"" - 1u);
    return !press_ends_is_open(clubd_press_desk_book(clubd_blocks_page.presses.context), 1, signs);
}

static bool own_draw_at_end(const char *body) {
    if (own_ended || !own_press_ended(body)) return true;
    for (uint32_t page = 0; page < OWN_PAGES; page++) {
        for (uint32_t width = 0; width < OWN_WIDTHS; width++) {
            if (!own_draw(page, own_wide[width], own_at_end[page][width])) return false;
        }
    }
    own_ended = true;
    return true;
}

static bool own_is_as_at_end(const char *press, uint32_t moment) {
    for (uint32_t page = 0; page < OWN_PAGES; page++) {
        for (uint32_t width = 0; width < OWN_WIDTHS; width++) {
            if (!own_draw(page, own_wide[width], own_now_text)) return false;
            if (strcmp(own_at_end[page][width], own_now_text) != 0) own_say(press, page, moment, "not whole when the press ended");
        }
    }
    return own_ended;
}

static bool own_send(const char *body) {
    core_buf_t text;
    CORE_BUF_START(&text, own_http);
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, strlen(body));
    core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token("page01"));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(body));
    if (core_buf_overflow(&text)) return false;
    clubd_kit_sim.client_count = keys_kit_held;
    const uint32_t client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), own_http, testfit_u32(core_buf_len(&text)));
    if (!hostsim_client_pages(&clubd_kit_sim, client)) return false;
    own_ended = false;
    for (uint32_t waited = 0; waited < OWN_ANSWER_MS && hostsim_body_of(&clubd_kit_sim, client).len == 0; waited++) {
        if (hostsim_run_for(&clubd_kit_sim, 1) != HOSTSIM_RUNNING || !own_draw_at_end(body)) return false;
    }
    return page_kit_status(client) == 200;
}

static bool own_pressed(const own_press *press) {
    if (!own_send(press->body())) return false;
    if (!press->asked) return page_kit_says("\"outcome\":\"done\"");
    if (!page_kit_says("\"outcome\":\"ask\"") || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    return page_ask_format_one("yes", page_ask_number, own_body) && own_send(own_body) && page_kit_says("\"outcome\":\"done\"");
}

static bool own_hold(uint32_t first) {
    size_t used = (size_t)snprintf(own_list, sizeof own_list, "{\"ask\":true,\"list\":%u,\"held\":[", ++own_number);
    for (uint32_t page = first; page < OWN_PAGES && page < first + OWN_LOT; page++) {
        used += (size_t)snprintf(own_list + used, sizeof own_list - used, "%s{\"at\":\"%s\",\"mark\":\"%llu\"}", page == first ? "" : ",",
                                 own_addresses[page], (unsigned long long)own_marks[page]);
    }
    used += (size_t)snprintf(own_list + used, sizeof own_list - used, "]}");
    return used < sizeof own_list && line_kit_say(own_list);
}

static bool own_hear(void) {
    char word[64];
    (void)snprintf(word, sizeof word, "\"checked\":true,\"list\":%u,", own_number);
    own_heard[0] = '\0';
    for (uint32_t waited = 0; waited < OWN_LINE_MS && strstr(own_heard, word) == NULL; waited++) {
        const size_t used = strlen(own_heard);
        if (!line_kit_listen(1)) return false;
        (void)snprintf(own_heard + used, sizeof own_heard - used, "%s", line_kit_heard);
    }
    char *end = strstr(own_heard, word);
    if (end != NULL) *end = '\0';
    return end != NULL;
}

static void own_note_named(uint32_t first) {
    for (uint32_t page = first; page < OWN_PAGES && page < first + OWN_LOT; page++) {
        char quoted[80];
        (void)snprintf(quoted, sizeof quoted, "\"%s\"", own_addresses[page]);
        own_named[page] = strstr(own_heard, quoted) != NULL;
    }
}

static bool own_phone_hears(const char *press) {
    for (uint32_t first = 0; first < OWN_PAGES; first += OWN_LOT) {
        if (!own_hold(first) || !own_hear()) return false;
        own_note_named(first);
    }
    for (uint32_t page = 0; page < OWN_PAGES; page++) {
        for (uint32_t width = 0; width < OWN_WIDTHS; width++) {
            if (!own_draw(page, own_wide[width], own_now_text)) return false;
            const bool may_differ = own_named[page] || own_is_late(own_now_text);
            if (!may_differ && strcmp(own_before[page][width], own_now_text) != 0) own_say(press, page, 0, "not heard by the phone");
        }
    }
    return true;
}

static const char *own_filled(const char *tap, const char *fields) {
    own_turn++;
    const int written = snprintf(own_body, sizeof own_body, "{\"tap\":\"%s\",\"fields\":%s,\"number\":\"%032x\"}", tap, fields, 0xABC000u + own_turn);
    return written > 0 && (size_t)written < sizeof own_body ? own_body : "";
}

static const char *own_read(void) {
    (void)snprintf(own_body, sizeof own_body,
                   "{\"tap\":\"knowhow.read\",\"thing\":\"%u\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", own_article);
    return own_body;
}

static const char *own_approve(void) {
    const char *post = posts_kit_numbers[POSTS_KIT_WAITING];
    return page_ask_compute_hash(post, page_ask_hash) && page_ask_format_tap(post, page_ask_hash, own_body) ? own_body : "";
}

static const char *own_income(void) {
    return own_filled("money.set_income", "{\"date\":\"2027-01-13\",\"bar\":70050,\"door\":28000,\"visitors\":40}");
}

static const char *own_income_in_june(void) {
    return own_filled("money.set_income", "{\"date\":\"2026-06-06\",\"bar\":51000,\"door\":12000}");
}

static const char *own_cost(void) {
    return own_filled("money.set_cost", "{\"line\":\"Cleaning\",\"date\":\"2027-01-13\",\"amount\":6000,\"vat\":\"0\"}");
}

static const char *own_cost_of_a_month(void) {
    return own_filled("money.set_cost", "{\"line\":\"Rent\",\"month\":\"2026-06-01\",\"amount\":90000,\"vat\":\"0\"}");
}

static const char *own_free(void) {
    return own_filled("sales.set_free", "{\"date\":\"2027-01-13\",\"people\":\"12\",\"reason\":\"Band guests\"}");
}

static const char *own_gap_usual(void) {
    return own_filled("money.answer_cost_gap", "{\"month\":\"2026-06-01\",\"gap\":\"line-1\",\"usual\":true}");
}

static const char *own_gap_bill(void) {
    return own_filled("money.answer_cost_gap",
                      "{\"month\":\"2026-06-01\",\"gap\":\"bill-2\","
                       "\"answers\":[{\"id\":1,\"label\":\"Power\",\"unit\":\"money\",\"number\":null,\"amount\":61540}]}");
}

static const char *own_table(void) {
    static char fields[OWN_TEXT_BYTES];
    (void)snprintf(fields, sizeof fields,
                   "{\"nights\":[{\"id\":\"2026-06-06%s\",\"number_2\":\"2\",\"missing_2\":true}],\"lines\":[{\"id\":\"%s\"}],\"bills\":[]}",
                   own_head + OWN_DAY_BYTES, own_head);
    return own_filled("money.fill_costs", fields);
}

static const char *own_till_day(void) {
    return own_filled("money.set_till_day", "{\"date\":\"2026-06-10\",\"only_till\":true}");
}

static const char *own_drop(void) {
    return own_filled("screens.drop", "{\"number\":\"1\"}");
}

static const char *own_keep(void) {
    return own_filled("screens.keep", "{\"number\":\"2\"}");
}

static const own_press own_presses[] = {
    {"knowhow.read", own_read, false}, {"posting.approve", own_approve, true}, {"money.set_income", own_income, true},
    {"money.set_income", own_income_in_june, true}, {"money.set_cost", own_cost, true}, {"money.set_cost", own_cost_of_a_month, true},
    {"sales.set_free", own_free, true}, {"money.fill_costs", own_table, true}, {"money.answer_cost_gap", own_gap_usual, true},
    {"money.answer_cost_gap", own_gap_bill, true}, {"screens.drop", own_drop, true}, {"screens.keep", own_keep, true},
    {"money.set_till_day", own_till_day, true}};

enum { OWN_PRESSES = sizeof own_presses / sizeof own_presses[0] };

static bool own_money(void) {
    static const char *const steps[] = {
        "\"action\":\"add_cost_line\",\"name\":\"Cleaning\",\"how\":\"per_hour\",\"confirm\":true,\"seen\":0",
        "\"action\":\"add_cost_line\",\"name\":\"Power\",\"how\":\"per_month\",\"confirm\":true,\"seen\":1",
        "\"action\":\"add_cost_line\",\"name\":\"Sound\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":2",
        "\"action\":\"add_cost_line\",\"name\":\"Rent\",\"how\":\"per_month\",\"confirm\":true,\"seen\":3",
        "\"action\":\"set_cost_rate\",\"line\":\"Cleaning\",\"from\":\"2026-06-22\",\"amount\":10,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":1",
        "\"action\":\"set_usual_crew\",\"from\":\"2026-06-22\",\"lines\":[{\"line\":\"Cleaning\",\"number\":6}],\"confirm\":true,\"seen\":5",
        ("\"action\":\"set_cost_rate\",\"line\":\"Power\",\"from\":\"2026-06-01\",\"amount\":620,\"vat\":0,\"about\":true,"
         "\"paid\":\"bank\",\"confirm\":true,\"seen\":2"),
        "\"action\":\"set_cost_rate\",\"line\":\"Sound\",\"from\":\"2026-06-01\",\"amount\":50,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":3",
        "\"action\":\"set_cost_position\",\"line\":\"Sound\",\"position\":\"Sound\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":8",
        "\"action\":\"set_income\",\"date\":\"2026-06-10\",\"bar\":16,\"door\":0"};
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        if (!keys_kit_call("caller01", "money", steps[index])) return false;
    }
    return true;
}

static bool own_post(void) {
    if (!keys_kit_channel_ready()) return false;
    if (!posts_kit_call("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                        "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1")) return false;
    return page_ask_compose("own-1", "Quiz night: bring two friends.", posts_kit_numbers[POSTS_KIT_WAITING]);
}

static bool own_must_read(void) {
    const knowhow_book *book;
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing\",\"body\":\"Wipe the counter.\"")) return false;
    book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    own_article = book->articles[0].article;
    (void)snprintf(own_arguments, sizeof own_arguments, "\"action\":\"require\",\"everyone\":true,\"article\":%u", own_article);
    return keys_kit_call("caller01", "knowhow", own_arguments);
}

static bool own_tries(void) {
    static const char page[] = "\"action\":\"try\",\"kind\":\"page\",\"name\":\"to_order\",\"reason\":\"One list\","
                               "\"made_from\":0,\"document\":{\"name\":\"to_order\","
                               "\"title\":\"To order\",\"address\":\"/to-order\",\"need\":[\"basic\"],\"menu\":{\"place\":8,\"icon\":\"localBar\"},"
                               "\"blocks\":[{\"block\":\"categories\"},{\"block\":\"system_now\"}]}";
    return keys_kit_call("caller01", "screens", page) && keys_kit_call("caller01", "screens", page);
}

static bool own_events(void) {
    keys_kit_sent.days = own_days;
    keys_kit_sent.nights = own_nights;
    keys_kit_sent.events = OWN_EVENTS;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, OWN_SYNC_MS) == HOSTSIM_RUNNING &&
           keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Sound\"");
}

static bool own_read_head(void) {
    const uint32_t gaps = OWN_PAGES - 1u;
    if (!own_draw(gaps, own_wide[1], own_now_text)) return false;
    const char *found = strstr(own_now_text, "\"id\":\"2026-06-01-");
    if (found == NULL || strcspn(found + sizeof "\"id\":\"" - 1u, "\"") != OWN_HEAD_ID) return false;
    memcpy(own_head, found + sizeof "\"id\":\"" - 1u, OWN_HEAD_ID);
    return true;
}

static bool own_club(void) {
    static char lines[2048];
    own_said[0] = '\0';
    own_turn = 0;
    (void)snprintf(lines, sizeof lines, "%s%s", OWN_LINES, keys_kit_lines);
    keys_kit_line_port = "18092";
    const bool started = till_kit_club(lines);
    keys_kit_line_port = NULL;
    if (!started || !own_events() || !own_money() || !own_post() || !own_must_read() || !own_tries()) return false;
    page_ask_install_ports();
    (void)snprintf(own_addresses[8], sizeof own_addresses[8], "/knowhow/%u", own_article);
    (void)snprintf(own_addresses[10], sizeof own_addresses[10], "/posts/%s", posts_kit_numbers[POSTS_KIT_WAITING]);
    own_now = hostsim_wall_ms(&clubd_kit_sim) / 1000;
    return own_read_head();
}

static void own_report(const char *deed) {
    fprintf(stderr, "own press %s:", deed);
    for (uint32_t page = 0; page < OWN_PAGES; page++) {
        if (own_changed[page] || own_named[page]) fprintf(stderr, " %s%s", own_addresses[page], own_changed[page] ? "" : "(named, the same)");
    }
    fprintf(stderr, "\n");
}

static void own_check_after(ctest_t *test, const char *deed) {
    for (uint32_t moment = 0; moment < OWN_MOMENTS; moment++) {
        const uint32_t since = moment == 0 ? 0 : own_moments[moment - 1u];
        CHECK_EQ_U64(test, hostsim_run_for(&clubd_kit_sim, own_moments[moment] - since), HOSTSIM_RUNNING);
        CHECK(test, own_look_at_all(deed, moment));
        if (moment < OWN_MOMENTS - 1u) CHECK(test, own_is_as_at_end(deed, moment));
    }
}

static void own_check_presses(ctest_t *test, uint32_t first) {
    CHECK(test, own_club());
    for (uint32_t index = first; index < OWN_PRESSES && index < first + OWN_PART; index++) {
        CHECK(test, own_keep_all() && line_kit_open("page01", "{\"v\":1,\"hello\":{\"mark\":\"1\"}}"));
        CHECK_EQ_STR(test, own_pressed(&own_presses[index]) ? "" : page_kit_reply, "");
        CHECK(test, own_is_as_at_end(own_presses[index].deed, 0) && own_phone_hears(own_presses[index].deed));
        own_check_after(test, own_presses[index].deed);
        own_report(own_presses[index].deed);
    }
    CHECK_EQ_STR(test, own_said, "");
}

static void t_every_page_that_reading_and_income_change_is_named_at_once(ctest_t *test) {
    own_check_presses(test, 0);
}

static void t_every_page_that_costs_change_is_named_at_once(ctest_t *test) {
    own_check_presses(test, OWN_PART);
}

static void t_every_page_that_answers_and_screens_change_is_named_at_once(ctest_t *test) {
    own_check_presses(test, 2u * OWN_PART);
}

static void t_every_page_that_a_day_of_the_till_changes_is_named_at_once(ctest_t *test) {
    own_check_presses(test, 3u * OWN_PART);
}

static bool own_keep_a_page(void) {
    if (!own_send(own_keep()) || !page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    return page_ask_format_one("yes", page_ask_number, own_body) && own_send(own_body) && page_kit_says("\"outcome\":\"done\"");
}

static bool own_page_is_late(uint32_t page) {
    return own_draw(page, own_wide[0], own_now_text) && own_is_late(own_now_text);
}

static void t_the_block_decides_which_page_the_line_tells_late(ctest_t *test) {
    CHECK(test, own_club() && own_page_is_late(OWN_SYSTEM));
    CHECK(test, own_keep_a_page());
    for (uint32_t page = 0; page < OWN_PAGES; page++) CHECK_EQ_U64(test, own_page_is_late(page), page == OWN_SYSTEM);
    (void)snprintf(own_addresses[OWN_SYSTEM], sizeof own_addresses[OWN_SYSTEM], "/to-order");
    CHECK(test, own_page_is_late(OWN_SYSTEM));
    (void)snprintf(own_addresses[OWN_SYSTEM], sizeof own_addresses[OWN_SYSTEM], "/system");
}

static void t_every_open_action_and_every_standard_page_is_here(ctest_t *test) {
    core_str_t name = {0};
    core_str_t text = {0};
    for (uint32_t rule = 0; rule < FRONT_PRESS_RULES; rule++) {
        bool found = front_press_names[rule].opened == FRONT_PRESS_CLOSED;
        for (uint32_t index = 0; index < OWN_PRESSES; index++) found = found || strcmp(own_presses[index].deed, front_press_names[rule].deed) == 0;
        CHECK(test, found);
    }
    for (uint32_t page = 0; clubd_screens_standard_at(SCREENBOOK_PAGE, page, &name, &text); page++) {
        bool found = false;
        for (uint32_t index = 0; index < OWN_PAGES; index++) found = found || core_str_eq(name, core_str_from_cstr(own_names[index]));
        CHECK(test, found);
    }
}

CTEST_SUITE("page_own_press",
            {"every_page_that_reading_and_income_change_is_named_at_once", t_every_page_that_reading_and_income_change_is_named_at_once},
            {"every_page_that_costs_change_is_named_at_once", t_every_page_that_costs_change_is_named_at_once},
            {"every_page_that_answers_and_screens_change_is_named_at_once", t_every_page_that_answers_and_screens_change_is_named_at_once},
            {"every_page_that_a_day_of_the_till_changes_is_named_at_once", t_every_page_that_a_day_of_the_till_changes_is_named_at_once},
            {"the_block_decides_which_page_the_line_tells_late", t_the_block_decides_which_page_the_line_tells_late},
            {"every_open_action_and_every_standard_page_is_here", t_every_open_action_and_every_standard_page_is_here})
