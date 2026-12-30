#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/page_first.h"
#include "apps/club/clubd/page_first_narrow.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { CALLS = 50, LOOKERS = 4, OPENINGS = 200, AT_ONCE = 10, HOUR_MS = 3600000 };

static const char NOTE_UNKNOWN[] = "\"note__unknown\":\"This sign-in is not known here. Ask an owner of the club.\"";
static const char NOTE_NO_PAGE[] = "There is no such page for you.";
static const char FIRST_LINE[] = "{\"at\":\"/\",\"title\":\"Friday 15 January\",\"how\":\"new\",\"surface\":\"page\"}\n";
static const char *const EVENING_DATA[] = {"Masks and Mirrors", "Velvet Saturday", "Paper Lanterns", "Bar", "Door", "Red Thread"};

static bool first_ready(void) {
    return page_kit_start("") && page_kit_club();
}

static bool first_says_nothing_of_the_club(void) {
    for (size_t index = 0; index < sizeof EVENING_DATA / sizeof EVENING_DATA[0]; index++) {
        if (page_kit_says(EVENING_DATA[index])) return false;
    }
    return !page_kit_says("calendar.upcoming") && !page_kit_says("shifts.mine");
}

static void first_shows(ctest_t *test, const char *const *texts) {
    for (uint32_t index = 0; texts[index] != NULL; index++) CHECK_EQ_STR(test, page_kit_says(texts[index]) ? texts[index] : "", texts[index]);
}

static void first_hides(ctest_t *test, const char *const *texts) {
    for (uint32_t index = 0; texts[index] != NULL; index++) CHECK_EQ_STR(test, page_kit_says(texts[index]) ? texts[index] : "", "");
}

static void t_a_known_person_gets_the_first_page(ctest_t *test) {
    static const char *const shown[] = {"\"As of 10:", "Bar Example", "### Coming nights", "\"from_before\":false", "\"near\":\"tomorrow\"",
                                        "\"start_at\":\"2027-01-17T21:30\"", "Masks and Mirrors", "Red Thread", "### My shifts",
                                        "\"Tonight, Fri 15 Jan\"", "\"21:30 to 01:30\"", NULL};
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, kit_said("serving pages on http://127.0.0.1:18101/"), 1);
    CHECK_EQ_U64(test, page_kit_get("/", "page02"), 200);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK(test, strncmp(page_kit_reply, FIRST_LINE, strlen(FIRST_LINE)) == 0);
    first_shows(test, shown);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=359&line=30", "page02"), 200);
    CHECK(test, page_kit_says("\"title\":\"Fri 15 Jan\""));
}

static uint32_t first_count(const char *text) {
    uint32_t found = 0;
    for (const char *place = strstr(page_kit_reply, text); place != NULL; place = strstr(place + 1, text)) found++;
    return found;
}

static bool first_parted(const char *now, const char *later) {
    if (now == NULL || later == NULL || now > later) return false;
    return strstr(now, "Masks and Mirrors") < later && strstr(now, "Velvet Saturday") > later && strstr(later, "Masks and Mirrors") == NULL;
}

static void t_tonight_stands_before_the_other_nights(ctest_t *test) {
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page04"), 200);
    CHECK(test, first_parted(strstr(page_kit_reply, "\"tonight\":{"), strstr(page_kit_reply, "\"nights\":{")));
    CHECK(test, page_kit_says("\"tonight\":{\"rows\":[{\"title\":\"Masks and Mirrors\",\"start_at\":\"2027-01-15T21:30\",\"from_before\":false}]"));
    CHECK(test, first_count("\"from_before\":") == 1);
    CHECK(test, page_kit_says("\"text\":\"### Tonight\"") && page_kit_says("\"next_may\",\"tonight_may\",\"nights_may\""));
}

static void t_a_narrow_page_has_each_name_below_its_day(ctest_t *test) {
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=359&line=30", "page02"), 200);
    CHECK(test, page_kit_says("\"id\":\"night_line\",\"component\":\"Column\"") && page_kit_says("\"id\":\"now\",\"component\":\"Column\""));
    CHECK(test, page_kit_says("\"id\":\"shift_line\",\"component\":\"Column\""));
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=360&line=30", "page02"), 200);
    CHECK(test, page_kit_says("\"id\":\"night_line\",\"component\":\"Row\"") && page_kit_says("\"id\":\"now\",\"component\":\"Row\""));
    CHECK(test, page_kit_says("\"id\":\"shift_line\",\"component\":\"Row\""));
}

static bool first_may_differ(core_str_t line) {
    static const char *const ids[] = {"now", "now_day", "now_title", "night_line", "night_day", "night_title", "shift_line", "shift_day", "shift_what"};
    core_str_t named = {0};
    core_str_t rest = {0};
    if (!core_str_starts_with(line, core_str_from_cstr("{\"id\":\""))) return false;
    (void)core_str_split_once((core_str_t){line.ptr + 7, line.len - 7}, core_str_from_cstr("\""), &named, &rest);
    for (size_t index = 0; index < sizeof ids / sizeof ids[0]; index++) {
        if (core_str_eq(named, core_str_from_cstr(ids[index]))) return true;
    }
    return false;
}

static void t_the_two_documents_differ_only_in_their_rows(ctest_t *test) {
    core_str_t wide = {(const char *)clubd_page_first, clubd_page_first_len};
    core_str_t narrow = {(const char *)clubd_page_first_narrow, clubd_page_first_narrow_len};
    core_str_t line;
    core_str_t other;
    uint32_t differ = 0;
    while (core_str_split_once(wide, core_str_from_cstr("\n"), &line, &wide) && core_str_split_once(narrow, core_str_from_cstr("\n"), &other, &narrow)) {
        if (core_str_eq(line, other)) continue;
        differ++;
        CHECK(test, first_may_differ(line) && first_may_differ(other));
    }
    CHECK_EQ_U64(test, differ, 9);
    CHECK_EQ_U64(test, wide.len + narrow.len, 0);
}

static void t_only_the_columns_of_the_document_leave_the_club(ctest_t *test) {
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK(test, page_kit_says("\"Your shift: ${day_words}, ${time_words}, ${position}.\"") && !page_kit_says("Your next shift"));
    CHECK_EQ_U64(test, first_count("e1000000"), 6);
    CHECK_EQ_U64(test, first_count("\"id\":\"e1000000-0000-0000-0000-0000000000"), 6);
    CHECK_EQ_U64(test, first_count("e1000000-0000-0000-0000-000000000001") + first_count("\"event\":\""), 0);
    CHECK_EQ_U64(test, first_count("Masks and Mirrors"), 2);
}

static void t_two_people_get_only_their_own_shifts(ctest_t *test) {
    static const char *const bar_sees[] = {"\"Bar\"", "\"Sun 17 Jan\"", NULL};
    static const char *const bar_never[] = {"\"Door\"", "Door Example", "zz-note-of-bar", NULL};
    static const char *const door_sees[] = {"\"Door\"", "\"Tomorrow, Sat 16 Jan\"", NULL};
    static const char *const door_never[] = {"\"Bar\"", "Bar Example", "\"Tonight, Fri 15 Jan\"", NULL};
    static const char *const other_sees[] = {"No shift is known for you.", "Masks and Mirrors", NULL};
    static const char *const other_never[] = {"\"Door\"", "\"Bar\"", NULL};
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    first_shows(test, bar_sees);
    first_hides(test, bar_never);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page03"), 200);
    first_shows(test, door_sees);
    first_hides(test, door_never);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page04"), 200);
    first_shows(test, other_sees);
    first_hides(test, other_never);
}

static void t_another_audience_an_unknown_and_a_former_person_get_nothing(ctest_t *test) {
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_people_known(), 5);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "caller01"), 401);
    CHECK_EQ_STR(test, page_kit_reply, "{}");
    CHECK_EQ_U64(test, page_kit_get("/", "caller01"), 401);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page06"), 200);
    CHECK(test, page_kit_says(NOTE_UNKNOWN) && first_says_nothing_of_the_club());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page05"), 200);
    CHECK(test, page_kit_says(NOTE_UNKNOWN) && first_says_nothing_of_the_club());
    CHECK_EQ_U64(test, page_kit_people_known(), 5);
}

static void first_check_no_owner(ctest_t *test, const char *token) {
    static const struct { const char *target; uint16_t status; } asks[] = {
        {"/", 200}, {"/night/2027-01-15", 200}, {"/look?at=/&wide=412&line=38", 200}, {"/look?at=/&wide=359&line=30", 200},
        {"/look?at=/cases/12&wide=412&line=38", 200}, {"/look?at=/?open=1&wide=412&line=38", 200}, {"/look?at=/people&from=/&wide=412&line=38", 200},
        {"/look", 400}, {"/look?at=/&wide=1&line=38", 400}, {"/app/in", 200}, {"/app/000000000000/club.js", 200},
        {"/app/000000000000/club.css", 200}, {"/app/people", 404}, {"/press", 404}, {"/a//b", 400}};
    static const char *const owners[] = {"Owner", "OWNER", "caller01", "caller02", "Bar Example", NULL};
    for (uint32_t index = 0; index < sizeof asks / sizeof asks[0]; index++) {
        uint32_t client;
        clubd_kit_sim.client_count = 0;
        client = page_kit_ask(asks[index].target, token);
        CHECK(test, client != 0 && page_kit_wait());
        CHECK_EQ_U64(test, page_kit_status(client), asks[index].status);
        for (uint32_t name = 0; owners[name] != NULL; name++) CHECK(test, !page_kit_sent(client, owners[name]));
        CHECK(test, hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait());
        CHECK_EQ_U64(test, page_kit_says("known here"), strncmp(asks[index].target, "/look?", 6) == 0 && asks[index].status == 200);
    }
}

static void t_an_unknown_and_an_inactive_person_never_read_who_owns_the_club(ctest_t *test) {
    static char unknown[PAGE_KIT_REPLY_BYTES];
    CHECK(test, page_kit_start("PAGE_LINKS=keys=https://keys.example.org\nPAGE_NOTE=Owner Example runs this\n") && page_kit_club());
    first_check_no_owner(test, "page06");
    first_check_no_owner(test, "page05");
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page06"), 200);
    memcpy(unknown, page_kit_reply, sizeof unknown);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page05"), 200);
    for (char *place = strstr(page_kit_reply, "caller05"); place != NULL; place = strstr(place, "caller05")) place[7] = '6';
    CHECK_EQ_STR(test, page_kit_reply, unknown);
}

static void t_a_known_person_without_a_right_is_told_so_and_not_called_unknown(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_NOTE=Ask Owner Example\n") && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get("/look?at=/cases/12&wide=412&line=38", "page04"), 200);
    CHECK(test, page_kit_says(NOTE_NO_PAGE) && page_kit_says("Ask Owner Example") && page_kit_says("Signed in as Coat Example"));
    CHECK(test, !page_kit_says("not known here"));
}

static void t_the_club_refuses_another_host_and_every_wrong_token(ctest_t *test) {
    static const struct { const char *token; const char *host; uint16_t status; } asks[] = {
        {"page02", "other.example.org", 403}, {"page02", "127.0.0.1:18101", 403}, {"page02", "keys.example.org", 403}, {"page02", "", 403},
        {NULL, "club.example.org", 401}, {"page_other_key", "club.example.org", 401}, {"page_expired", "club.example.org", 401},
        {"caller02", "club.example.org", 401}, {"wrong_audience", "club.example.org", 401}, {"page02", "club.example.org", 200}};
    CHECK(test, first_ready());
    for (uint32_t index = 0; index < sizeof asks / sizeof asks[0]; index++) {
        uint32_t client;
        clubd_kit_sim.client_count = 0;
        client = page_kit_ask_host(page_kit_first, asks[index].token, asks[index].host);
        CHECK(test, client != 0 && page_kit_wait());
        CHECK_EQ_U64(test, page_kit_status(client), asks[index].status);
        CHECK(test, asks[index].status == 200 || strcmp(page_kit_reply, "{}") == 0);
        CHECK(test, hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait());
    }
}

static uint8_t first_seat_of(uint8_t driver_id) {
    const root_pages *pages = &clubd_kit_sim.memory.pages;
    for (uint8_t index = 0; index < pages->table_count; index++) {
        if (pages->table[index].driver_id == driver_id) return pages->table[index].slot;
    }
    return UINT8_MAX;
}

static void first_check_table(ctest_t *test, const char *more, uint8_t seats) {
    uint8_t count = 0;
    CHECK(test, page_kit_start(more) && page_kit_club());
    CHECK(test, clubd_kit_sim.memory.hooks.planned && clubd_kit_sim.memory.args.hooks_port == 0);
    CHECK(test, root_active_drivers(&clubd_kit_sim.memory, &count) == clubd_kit_sim.memory.pages.table);
    CHECK_EQ_U64(test, count, seats);
    CHECK_EQ_U64(test, first_seat_of(ROOT_DRIVER_SOCKET), seats - 1u);
    CHECK_EQ_U64(test, first_seat_of(ROOT_DRIVER_PAGES), seats - 2u);
    CHECK(test, first_seat_of(ROOT_DRIVER_HOOKS) < seats - 2u);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK(test, page_kit_says("Masks and Mirrors"));
}

static void t_the_pages_run_in_the_table_with_hooks_which_the_club_has(ctest_t *test) {
    first_check_table(test, "", 10);
    CHECK_EQ_U64(test, first_seat_of(ROOT_DRIVER_KEYS), UINT8_MAX);
    first_check_table(test, keys_kit_lines, 11);
    CHECK_EQ_U64(test, kit_said("serving keys"), 1);
    CHECK(test, first_seat_of(ROOT_DRIVER_KEYS) < 9);
}

static void t_a_known_person_who_is_no_owner_gets_the_page_too(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_LINKS=keys=https://keys.example.org;staff=https://staff.example.org\n") && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page04"), 200);
    CHECK(test, page_kit_says("Masks and Mirrors"));
    CHECK(test, page_kit_says("https://staff.example.org") && !page_kit_says("keys.example.org"));
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page01"), 200);
    CHECK(test, page_kit_says("https://staff.example.org") && page_kit_says("https://keys.example.org"));
}

static void t_an_address_without_a_page_has_the_calm_sentence(ctest_t *test) {
    static const char *const targets[] = {"/look?at=/cases/12&wide=412&line=38", "/look?at=/night/2027-01-15&wide=412&line=38",
                                          "/look?at=/guests?open=1&wide=412&line=38"};
    CHECK(test, first_ready());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, page_kit_get(targets[index], "page04"), 200);
        CHECK(test, page_kit_says(NOTE_NO_PAGE) && page_kit_says("To Tonight") && page_kit_says("\"_go./\""));
        CHECK(test, first_says_nothing_of_the_club());
    }
    CHECK_EQ_U64(test, page_kit_get("/look?at=/?open=1&wide=412&line=38", "page02"), 400);
}

static void t_an_empty_club_has_calm_words(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_NOTE=Practice: nothing here is real.\n"));
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK(test, page_kit_says("No shift is known for you.") && page_kit_says("No later nights are planned yet."));
    CHECK(test, page_kit_says("Practice: nothing here is real."));
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page09"), 200);
    CHECK(test, !page_kit_says("Practice") && page_kit_says(NOTE_UNKNOWN));
}

static void t_below_tonight_alone_no_later_nights_are_planned(ctest_t *test) {
    static const char *const nights[] = {"Night A"};
    CHECK(test, page_kit_start(""));
    keys_kit_sent.nights = nights;
    keys_kit_sent.events = 1;
    CHECK(test, keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, 30000) == HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK(test, page_kit_says("Night A") && !page_kit_says("No night is planned for tonight."));
    CHECK(test, page_kit_says("No later nights are planned yet.") && !page_kit_says("No nights are planned yet."));
}

static void t_a_club_without_an_owner_opens_no_port(ctest_t *test) {
    CHECK(test, page_kit_start_without_owner());
    CHECK_EQ_U64(test, kit_said("no page server: no owner is set"), 1);
    CHECK_EQ_U64(test, kit_said("serving pages"), 0);
    CHECK_EQ_U64(test, clubd_kit_sim.pages_port, 0);
}

static bool first_run(uint32_t looks, page_kit_record *record) {
    static const char *const tokens[LOOKERS] = {"page01", "page02", "page03", "page04"};
    if (!first_ready()) return false;
    for (uint32_t call = 0; call < CALLS; call++) {
        hostsim_request request = {.token = hostsim_token("caller02"), .body = core_str_from_cstr(
            "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"shifts\",\"arguments\":{\"action\":\"mine\"}}}")};
        uint32_t answered = 0;
        clubd_kit_sim.client_count = 0;
        for (uint32_t look = 0; look < looks; look++) (void)page_kit_ask(page_kit_first, tokens[(call * looks + look) % LOOKERS]);
        answered = hostsim_post(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), &request);
        if (!page_kit_wait() || !clubd_kit_answer_has(answered, "Masks and Mirrors")) return false;
        for (uint32_t client = 1; client <= looks; client++) {
            if (page_kit_status(client) != 200 || !page_kit_says("Masks and Mirrors")) return false;
        }
    }
    return page_kit_stop(record);
}

static void t_a_hundred_looks_beside_fifty_calls_change_nothing(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, first_run(0, &without));
    CHECK(test, first_run(2, &with));
    CHECK(test, without.next_seq[0] > 1 && without.log_bytes > 0 && without.state_count > 20);
    for (uint32_t system = 0; system < PAGE_KIT_SYSTEMS; system++) CHECK_EQ_U64(test, with.next_seq[system], without.next_seq[system]);
    CHECK_EQ_U64(test, with.log_bytes, without.log_bytes);
    CHECK_EQ_MEM(test, with.log, sizeof with.log, without.log, sizeof without.log);
    CHECK_EQ_MEM(test, with.states, sizeof with.states, without.states, sizeof without.states);
    CHECK_EQ_U64(test, with.state_count, without.state_count);
}

static void first_open_some(ctest_t *test, uint32_t kind) {
    static const char *const targets[] = {"/", "/look?at=/no/page&wide=412&line=38", "/press", "/a//b"};
    clubd_kit_sim.client_count = 0;
    for (uint32_t index = 0; index < AT_ONCE; index++) {
        uint32_t client = page_kit_ask(targets[(index + kind) % 4], index % 3 == 0 ? "caller01" : "page02");
        CHECK(test, client != 0);
        if (index % 2 == 0) CHECK(test, hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim) + index));
    }
    CHECK(test, page_kit_wait() && page_kit_wait());
}

static void t_two_hundred_openings_leave_no_place_taken(ctest_t *test) {
    CHECK(test, first_ready());
    for (uint32_t opened = 0; opened < OPENINGS; opened += AT_ONCE) first_open_some(test, opened / AT_ONCE);
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, 61000), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, page_kit_open(), 0);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK_EQ_U64(test, page_kit_open(), 0);
}

static void t_a_restart_in_the_middle_of_a_look_gives_the_same_page_again(ctest_t *test) {
    static char before[PAGE_KIT_REPLY_BYTES];
    uint32_t client;
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    memcpy(before, page_kit_reply, sizeof before);
    clubd_kit_sim.client_count = 0;
    client = page_kit_ask(page_kit_first, "page02");
    for (uint32_t turn = 0; turn < 3; turn++) CHECK_EQ_I64(test, hostsim_turn(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, page_kit_open(), 1);
    CHECK(test, clubd_kit_stopped());
    CHECK_EQ_U64(test, hostsim_answer_of(&clubd_kit_sim, client).len, 0);
    CHECK_EQ_I64(test, hostsim_start(&clubd_kit_sim), HOSTSIM_RUNNING);
    CHECK(test, page_kit_wait());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, before);
}

static void t_the_hour_tells_page_names_only(ctest_t *test) {
    CHECK(test, first_ready());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/cases/12&wide=412&line=38", "page02"), 200);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page06"), 200);
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, HOUR_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, page_kit_get("/", "page02"), 200);
    CHECK_EQ_U64(test, kit_said("looks 10:00: tonight 1, other 2"), 1);
    CHECK_EQ_U64(test, kit_said("slow 10:00: page tonight"), 1);
    CHECK_EQ_U64(test, kit_said("example.org") + kit_said("cases"), 0);
    CHECK_EQ_U64(test, keys_kit_found("wide=412") + keys_kit_found("page06"), 0);
}

static void t_lines_of_later_pages_do_not_stop_the_program(ctest_t *test) {
    CHECK(test, page_kit_start("PAGE_OPEN=tonight=owners;cases=off;team=all\nPAGE_PRESS=till;price\n"));
    CHECK_EQ_U64(test, kit_said("serving pages on http://127.0.0.1:18101/"), 1);
    CHECK_EQ_U64(test, kit_said("PAGE_"), 0);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
}

static bool first_silent_run(const root_config *root, page_kit_record *record) {
    if (!keys_kit_start_with(root, "") || !page_kit_club() || clubd_kit_sim.pages_port != 0) return false;
    return kit_said("page") == 0 && page_kit_stop(record);
}

static void t_without_the_lines_the_server_is_as_before(ctest_t *test) {
    static root_config older;
    static page_kit_record before;
    static page_kit_record now;
    uint32_t lines;
    older = clubd_root_config;
    older.club_page = NULL;
    CHECK(test, first_silent_run(&older, &before));
    lines = hostsim_line_count(&clubd_kit_sim);
    CHECK(test, first_silent_run(&clubd_root_config, &now));
    CHECK_EQ_U64(test, hostsim_line_count(&clubd_kit_sim), lines);
    CHECK_EQ_MEM(test, &now, sizeof now, &before, sizeof before);
}

static bool first_thirteen(void) {
    static const char *const nights[] = {"Night A", "Night B", "Night C", "Night D", "Night E", "Night F", "Night G", "Night H", "Night I", "Night J",
                                         "Night K", "Night L", "Night M"};
    if (!first_ready()) return false;
    keys_kit_sent.nights = nights;
    keys_kit_sent.events = 13;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, 30000) == HOSTSIM_RUNNING;
}

static uint32_t first_unanswered(void) {
    static const char *const answered[] = {"\"name\":\"_again\"", "\"name\":\"_next\"", "\"name\":\"_first\"", "\"name\":\"_go./\"",
                                           "\"name\":\"_signin\""};
    uint32_t buttons = first_count("\"name\":\"_");
    for (size_t index = 0; index < sizeof answered / sizeof answered[0]; index++) buttons -= first_count(answered[index]);
    return buttons;
}

static void t_no_page_of_the_club_has_a_button_nobody_answers(ctest_t *test) {
    static const char *const people[] = {"page02", "page03", "page04", "page05", "page06"};
    CHECK(test, first_thirteen());
    for (uint32_t index = 0; index < 5; index++) {
        CHECK_EQ_U64(test, page_kit_get(page_kit_first, people[index]), 200);
        CHECK_EQ_U64(test, first_unanswered(), 0);
        CHECK_EQ_U64(test, first_count("\"name\":\"_next\""), index < 3);
        CHECK_EQ_U64(test, first_count("Show the next ones"), index < 3);
        CHECK_EQ_U64(test, page_kit_says("\"2 more nights.\""), index < 3);
        CHECK(test, !page_kit_says("Ask Claude for the whole list") && !page_kit_says("\"_first\""));
    }
}

static void t_the_next_ones_are_the_rest_of_the_nights(ctest_t *test) {
    static const char rest[] = "/look?at=/?after=nights.e1000000-0000-0000-0000-000000000011&wide=412&line=38";
    static const char *const shown[] = {"\"Night A\"", "\"Night L\"", "\"Night M\"", "\"You see 11 to 12 of 12.\"",
                                        "Back to the first", "\"name\":\"_first\"", NULL};
    static const char *const hidden[] = {"\"Night B\"", "\"Night K\"", "_next", "more nights", "This list has changed", NULL};
    CHECK(test, first_thirteen());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page04"), 200);
    CHECK(test, page_kit_says("\"after__nights\":\"e1000000-0000-0000-0000-000000000011\"") && !page_kit_says("\"Night L\""));
    CHECK_EQ_U64(test, page_kit_get(rest, "page04"), 200);
    first_shows(test, shown);
    first_hides(test, hidden);
    CHECK_EQ_U64(test, first_unanswered(), 0);
}

static void t_a_night_that_is_gone_starts_the_list_at_the_first_one(ctest_t *test) {
    static const char *const gone[] = {"/look?at=/?after=nights.e1000000-0000-0000-0000-000000000001&wide=412&line=38",
                                       "/look?at=/?after=nights.e1000000-0000-0000-0000-000000000013&wide=412&line=38",
                                       "/look?at=/?after=nights.e2000000-0000-0000-0000-000000000011&wide=412&line=38"};
    CHECK(test, first_thirteen());
    for (size_t index = 0; index < sizeof gone / sizeof gone[0]; index++) {
        CHECK_EQ_U64(test, page_kit_get(gone[index], "page04"), 200);
        CHECK(test, page_kit_says("This list has changed, so it starts at the first one again. You see 1 to 10 of 12."));
        CHECK(test, page_kit_says("\"Night B\"") && page_kit_says("\"name\":\"_next\"") && !page_kit_says("\"_first\""));
    }
}

static uint16_t first_status_of(const char *target) {
    uint32_t client;
    uint16_t status;
    clubd_kit_sim.client_count = 0;
    client = page_kit_ask(target, "page02");
    if (client == 0 || !page_kit_wait()) return 0;
    status = page_kit_status(client);
    return hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait() ? status : 0;
}

static void t_another_name_behind_the_address_is_refused(ctest_t *test) {
    static const char *const wrong[] = {"open=1", "after", "after=", "after=nights", "after=nights.", "before=nights.e1000000-0000-0000-0000-000000000011",
                                        "after=tonight.e1000000-0000-0000-0000-000000000011", "after=shifts.e1000000-0000-0000-0000-000000000011",
                                        "after=nights.e1000000-0000-0000-0000-00000000001", "after=nights.e1000000-0000-0000-0000-0000000000111", ""};
    char target[160];
    CHECK(test, first_ready());
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        (void)snprintf(target, sizeof target, "/look?at=/?%s&wide=412&line=38", wrong[index]);
        CHECK_EQ_U64(test, first_status_of(target), 400);
        CHECK_EQ_STR(test, page_kit_reply, "{}");
    }
}

CTEST_SUITE("clubd_page_first",
            {"a_known_person_gets_the_first_page", t_a_known_person_gets_the_first_page},
            {"no_page_of_the_club_has_a_button_nobody_answers", t_no_page_of_the_club_has_a_button_nobody_answers},
            {"the_next_ones_are_the_rest_of_the_nights", t_the_next_ones_are_the_rest_of_the_nights},
            {"a_night_that_is_gone_starts_the_list_at_the_first_one", t_a_night_that_is_gone_starts_the_list_at_the_first_one},
            {"another_name_behind_the_address_is_refused", t_another_name_behind_the_address_is_refused},
            {"tonight_stands_before_the_other_nights", t_tonight_stands_before_the_other_nights},
            {"a_narrow_page_has_each_name_below_its_day", t_a_narrow_page_has_each_name_below_its_day},
            {"the_two_documents_differ_only_in_their_rows", t_the_two_documents_differ_only_in_their_rows},
            {"only_the_columns_of_the_document_leave_the_club", t_only_the_columns_of_the_document_leave_the_club},
            {"two_people_get_only_their_own_shifts", t_two_people_get_only_their_own_shifts},
            {"another_audience_an_unknown_and_a_former_person_get_nothing", t_another_audience_an_unknown_and_a_former_person_get_nothing},
            {"a_known_person_who_is_no_owner_gets_the_page_too", t_a_known_person_who_is_no_owner_gets_the_page_too},
            {"an_unknown_and_an_inactive_person_never_read_who_owns_the_club", t_an_unknown_and_an_inactive_person_never_read_who_owns_the_club},
            {"a_known_person_without_a_right_is_told_so_and_not_called_unknown", t_a_known_person_without_a_right_is_told_so_and_not_called_unknown},
            {"the_club_refuses_another_host_and_every_wrong_token", t_the_club_refuses_another_host_and_every_wrong_token},
            {"the_pages_run_in_the_table_with_hooks_which_the_club_has", t_the_pages_run_in_the_table_with_hooks_which_the_club_has},
            {"an_address_without_a_page_has_the_calm_sentence", t_an_address_without_a_page_has_the_calm_sentence},
            {"an_empty_club_has_calm_words", t_an_empty_club_has_calm_words},
            {"below_tonight_alone_no_later_nights_are_planned", t_below_tonight_alone_no_later_nights_are_planned},
            {"a_club_without_an_owner_opens_no_port", t_a_club_without_an_owner_opens_no_port},
            {"a_hundred_looks_beside_fifty_calls_change_nothing", t_a_hundred_looks_beside_fifty_calls_change_nothing},
            {"two_hundred_openings_leave_no_place_taken", t_two_hundred_openings_leave_no_place_taken},
            {"a_restart_in_the_middle_of_a_look_gives_the_same_page_again", t_a_restart_in_the_middle_of_a_look_gives_the_same_page_again},
            {"the_hour_tells_page_names_only", t_the_hour_tells_page_names_only},
            {"lines_of_later_pages_do_not_stop_the_program", t_lines_of_later_pages_do_not_stop_the_program},
            {"without_the_lines_the_server_is_as_before", t_without_the_lines_the_server_is_as_before})
