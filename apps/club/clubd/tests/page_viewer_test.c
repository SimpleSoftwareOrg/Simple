#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"

enum { VIEWER_TARGET_BYTES = 128, VIEWER_LOOKS = 8, VIEWER_ARENA_BYTES = 2097152, VIEWER_NAMES_BYTES = 128 };

static const char VIEWER_SETTINGS[] = "PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\nPAGE_NOTE=Owner Example runs this\n"
                                      "PAGE_LINKS=keys=https://keys.example.org;staff=https://staff.example.org;shift_sheet=https://sheet.example.org;"
                                      "site=https://www.example.org\n";
static const char *const VIEWER_NEVER[] = {"Owner", "Bar Example", "Door Example", "Coat Example", "Former Example", "caller0", "@example.org",
                                           "zz-note-of-bar", "\"Bar\"", "\"Door\"", "21:30 to 01:30", "No shift is known", "New shifts stand here",
                                           "keys.example.org", "staff.example.org", "sheet.example.org", "Practice", "not known here"};

static void viewer_admit(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
}

static void viewer_admit_people(void) {
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("page_audience");
}

static bool viewer_club(void) {
    if (!page_kit_start(VIEWER_SETTINGS) || !page_kit_club()) return false;
    viewer_admit();
    return true;
}

static void viewer_sees_no_person(ctest_t *test) {
    for (size_t index = 0; index < sizeof VIEWER_NEVER / sizeof VIEWER_NEVER[0]; index++) {
        CHECK_EQ_STR(test, page_kit_says(VIEWER_NEVER[index]) ? VIEWER_NEVER[index] : "", "");
    }
}

static void t_the_viewer_sees_the_nights_and_nobody(ctest_t *test) {
    CHECK(test, viewer_club());
    CHECK_EQ_U64(test, page_kit_get("/", "service_reader"), 200);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "service_reader"), 200);
    CHECK(test, page_kit_says("Signed in as Viewer, look only") && page_kit_says("Not for this login: the shifts."));
    CHECK(test, page_kit_says("Masks and Mirrors") && page_kit_says("Red Thread") && page_kit_says("https://www.example.org"));
    CHECK(test, !page_kit_says("An owner can give it to you") && !page_kit_says("Not for this login: the calendar."));
    viewer_sees_no_person(test);
    CHECK_EQ_U64(test, page_kit_get("/look?at=/&wide=359&line=30", "service_reader"), 200);
    CHECK(test, page_kit_says("Masks and Mirrors"));
    viewer_sees_no_person(test);
}

static const json_value_t *viewer_rows(const char *source) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[VIEWER_ARENA_BYTES];
    core_str_t rest = core_str_from_cstr(page_kit_reply);
    core_str_t line = {0};
    core_arena_t arena;
    json_limits_t limits = json_limits_default();
    if (!core_arena_init(&arena, bytes, sizeof bytes)) return NULL;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        const json_value_t *root = NULL;
        if (json_parse(&arena, line, &limits, (json_output_t){&root, NULL}) != JSON_OK) return NULL;
        const json_value_t *data = json_obj_get(json_obj_get(root, core_str_from_cstr("updateDataModel")), core_str_from_cstr("value"));
        const json_value_t *rows = json_obj_get(json_obj_get(data, core_str_from_cstr(source)), core_str_from_cstr("rows"));
        if (rows != NULL) return rows;
    }
    return NULL;
}

static const char *viewer_columns(const json_value_t *row) {
    static char names[VIEWER_NAMES_BYTES];
    core_buf_t out;
    memset(names, 0, sizeof names);
    if (!core_buf_init(&out, names, sizeof names - 1u)) return "";
    for (size_t index = 0; index < json_len(row); index++) {
        if (index > 0) core_buf_put_char(&out, ' ');
        core_buf_put_str(&out, json_key_at(row, index));
    }
    return names;
}

static void viewer_gets_exactly(ctest_t *test, const char *source, size_t least, const char *columns) {
    const json_value_t *rows = viewer_rows(source);
    CHECK(test, json_len(rows) >= least);
    for (size_t index = 0; index < json_len(rows); index++) CHECK_EQ_STR(test, viewer_columns(json_at(rows, index)), columns);
}

static void t_the_viewer_gets_exactly_the_named_columns_of_a_night(ctest_t *test) {
    static const char *const looks[] = {"/look?at=/&wide=412&line=38", "/look?at=/&wide=359&line=30", "/look?at=/?area=door&wide=412&line=38"};
    CHECK(test, viewer_club());
    for (size_t index = 0; index < sizeof looks / sizeof looks[0]; index++) {
        CHECK_EQ_U64(test, page_kit_get(looks[index], "service_reader"), 200);
        viewer_gets_exactly(test, "tonight", 1, "title start_at from_before");
        viewer_gets_exactly(test, "nights", 3, "id title night_day start_at near");
        viewer_gets_exactly(test, "next", 0, "");
        viewer_gets_exactly(test, "shifts", 0, "");
    }
}

static void t_the_page_of_a_person_is_the_same_beside_a_viewer(ctest_t *test) {
    static char before[PAGE_KIT_REPLY_BYTES];
    CHECK(test, page_kit_start(strchr(VIEWER_SETTINGS, '\n') + 1) && page_kit_club());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    memcpy(before, page_kit_reply, sizeof before);
    CHECK(test, viewer_club());
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "service_reader"), 200);
    viewer_admit_people();
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, before);
    CHECK(test, page_kit_says("Bar Example") && page_kit_says("Owner Example runs this") && !page_kit_says("Not for this login"));
}

static void t_the_standard_page_of_each_area(ctest_t *test) {
    static const char *const areas[] = {"bar", "door", "hosts", "events", "office"};
    CHECK(test, viewer_club());
    for (size_t index = 0; index < sizeof areas / sizeof areas[0]; index++) {
        char target[VIEWER_TARGET_BYTES];
        char words[VIEWER_TARGET_BYTES];
        (void)snprintf(target, sizeof target, "/look?at=/?area=%s&wide=412&line=38", strcmp(areas[index], "hosts") == 0 ? "host" : areas[index]);
        (void)snprintf(words, sizeof words, "The standard page of the %s. Today every area has the same one.", areas[index]);
        CHECK_EQ_U64(test, page_kit_get(target, "service_reader"), 200);
        CHECK(test, page_kit_says(words) && page_kit_says("Masks and Mirrors") && page_kit_says("Not for this login: the shifts."));
        viewer_sees_no_person(test);
    }
}

static uint16_t viewer_asks_once(const char *target, const char *token_name) {
    uint32_t client;
    uint16_t status;
    clubd_kit_sim.client_count = 0;
    client = page_kit_ask(target, token_name);
    if (client == 0 || !page_kit_wait()) return 0;
    status = page_kit_status(client);
    return hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait() ? status : 0;
}

static void t_an_area_is_known_and_asked_only_by_the_viewer(ctest_t *test) {
    static const char more[] = "/look?at=/?area=bar,after=nights.e1000000-0000-0000-0000-000000000003&wide=412&line=38";
    static const char *const wrong[] = {
        "/look?at=/?area=pay&wide=412&line=38", "/look?at=/?area=&wide=412&line=38",
        "/look?at=/?area=bar,&wide=412&line=38", "/look?at=/?area=bar,area=door&wide=412&line=38",
        "/look?at=/?open=1&wide=412&line=38", "/look?at=/?area=bars&wide=412&line=38"};
    CHECK(test, viewer_club());
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) CHECK_EQ_U64(test, viewer_asks_once(wrong[index], "service_reader"), 400);
    CHECK_EQ_U64(test, viewer_asks_once(more, "service_reader"), 200);
    CHECK(test, page_kit_says("The standard page of the bar."));
    viewer_admit_people();
    CHECK_EQ_U64(test, viewer_asks_once("/look?at=/?area=bar&wide=412&line=38", "page02"), 400);
    CHECK_EQ_U64(test, viewer_asks_once("/look?at=/?area=bar&wide=412&line=38", "page01"), 400);
}

static void t_every_other_page_is_closed_with_calm_words(ctest_t *test) {
    static const char *const targets[] = {"/look?at=/cases/12&wide=412&line=38", "/look?at=/guests?open=1&wide=412&line=38",
                                          "/look?at=/money&wide=412&line=38", "/look?at=/inbox&wide=412&line=38"};
    CHECK(test, viewer_club());
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, page_kit_get(targets[index], "service_reader"), 200);
        CHECK(test, page_kit_says("There is no such page for you.") && !page_kit_says("Masks and Mirrors"));
        viewer_sees_no_person(test);
    }
}

static void t_without_the_line_the_login_gets_nothing(ctest_t *test) {
    CHECK(test, page_kit_start("") && page_kit_club());
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK_EQ_U64(test, viewer_asks_once(page_kit_first, "service_reader"), 403);
    CHECK_EQ_STR(test, page_kit_reply, "{}");
    CHECK(test, viewer_club());
    CHECK_EQ_U64(test, viewer_asks_once(page_kit_first, "service_other"), 403);
    CHECK_EQ_U64(test, viewer_asks_once(page_kit_first, "email_and_client"), 403);
}

static void t_its_looks_are_said_by_count_and_hour_and_name_nobody(ctest_t *test) {
    CHECK(test, viewer_club());
    CHECK_EQ_U64(test, page_kit_people_known(), 5);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "service_reader"), 200);
    CHECK_EQ_U64(test, page_kit_get(page_kit_first, "service_reader"), 200);
    CHECK_EQ_U64(test, kit_said("clubd: viewer "), 2);
    CHECK_EQ_U64(test, kit_said(":00: look 2"), 1);
    CHECK_EQ_U64(test, kit_said(".access"), 0);
    CHECK_EQ_U64(test, page_kit_people_known(), 5);
}

static bool viewer_run(uint32_t looks, page_kit_record *record) {
    if (!viewer_club()) return false;
    for (uint32_t look = 0; look < VIEWER_LOOKS; look++) {
        clubd_kit_sim.client_count = 0;
        if (look < looks && page_kit_ask(page_kit_first, "service_reader") == 0) return false;
        if (!page_kit_wait() || (look < looks && page_kit_status(1) != 200)) return false;
    }
    return page_kit_stop(record);
}

static void t_its_looks_leave_no_event_and_no_state(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, viewer_run(0, &without));
    CHECK(test, viewer_run(VIEWER_LOOKS, &with));
    CHECK(test, without.next_seq[0] > 1 && without.log_bytes > 0 && without.state_count > 20);
    CHECK_EQ_MEM(test, with.next_seq, sizeof with.next_seq, without.next_seq, sizeof without.next_seq);
    CHECK_EQ_U64(test, with.log_bytes, without.log_bytes);
    CHECK_EQ_MEM(test, with.log, sizeof with.log, without.log, sizeof without.log);
    CHECK_EQ_MEM(test, with.states, sizeof with.states, without.states, sizeof without.states);
}

CTEST_SUITE("clubd_page_viewer", {"the_viewer_sees_the_nights_and_nobody", t_the_viewer_sees_the_nights_and_nobody},
            {"the_viewer_gets_exactly_the_named_columns_of_a_night", t_the_viewer_gets_exactly_the_named_columns_of_a_night},
            {"the_page_of_a_person_is_the_same_beside_a_viewer", t_the_page_of_a_person_is_the_same_beside_a_viewer},
            {"the_standard_page_of_each_area", t_the_standard_page_of_each_area},
            {"an_area_is_known_and_asked_only_by_the_viewer", t_an_area_is_known_and_asked_only_by_the_viewer},
            {"every_other_page_is_closed_with_calm_words", t_every_other_page_is_closed_with_calm_words},
            {"without_the_line_the_login_gets_nothing", t_without_the_line_the_login_gets_nothing},
            {"its_looks_are_said_by_count_and_hour_and_name_nobody", t_its_looks_are_said_by_count_and_hour_and_name_nobody},
            {"its_looks_leave_no_event_and_no_state", t_its_looks_leave_no_event_and_no_state})
