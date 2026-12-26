#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/pagestand.h"

enum { PAGES_KEPT = 32, PAGES_LINES_BYTES = 1024 };

static const char PAGES_SERVED[] = "serving pages on http://127.0.0.1:18101/";
static const char PAGES_KEYS[] = "KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\n"
                                 "KEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\n";

static char pages_kept[PAGES_KEPT][HOSTSIM_LINE_BYTES];
static char pages_text[PAGES_LINES_BYTES];
static uint32_t pages_kept_count;
static uint64_t pages_kept_ms;
static uint64_t pages_kept_file;

static const char *pages_with(const char *more) {
    core_buf_t text;
    memset(pages_text, 0, sizeof pages_text);
    if (!core_buf_init(&text, pages_text, sizeof pages_text - 1u)) return "";
    core_buf_put_str(&text, core_str_from_cstr(pagestand_lines));
    core_buf_put_str(&text, core_str_from_cstr(more));
    return core_buf_overflow(&text) ? "" : pages_text;
}

static bool pages_count_record(void *context, const rawfile_record *record) {
    uint64_t *count = context;
    (void)record;
    (*count)++;
    return true;
}

static uint64_t pages_records(void) {
    uint64_t count = 0;
    return hostsim_records(&fix_sim, pages_count_record, &count) == RAWFILE_OK ? count : UINT64_MAX;
}

static bool pages_memory_empty(void) {
    const unsigned char *bytes = (const void *)&fix_sim.memory.pages.server;
    for (size_t index = 0; index < sizeof fix_sim.memory.pages.server; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void check_no_pages(ctest_t *test) {
    uint32_t client = pagestand_request("/", "page01");
    CHECK(test, vault_connector_answers());
    CHECK_EQ_U64(test, hostsim_answer_of(&fix_sim, client).len, 0);
    CHECK_EQ_U64(test, fix_sim.pages_port, 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "serving pages"), 0);
}

static void t_the_pages_answer_on_their_own_port_beside_the_connector(ctest_t *test) {
    CHECK(test, pagestand_started(pagestand_lines));
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, PAGES_SERVED), 1);
    CHECK_EQ_U64(test, pagestand_errors(), 0);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 9);
    CHECK_EQ_U64(test, pagestand_get("/", "page01"), 200);
    CHECK_EQ_U64(test, pagestand_get("/look?wide=412&line=38&at=/", "page01"), 200);
    CHECK(test, core_str_eq(hostsim_body_of(&fix_sim, fix_sim.client_count), core_str_from_cstr("{\"stand\":1}\n")));
    CHECK_EQ_U64(test, pagestand_get("/", "caller01"), 401);
    CHECK(test, vault_connector_answers());
    CHECK(test, pagestand_book.memory_given);
    CHECK_EQ_U64(test, pagestand_book.told, 1);
}

static void t_pages_and_keys_run_beside_each_other(ctest_t *test) {
    CHECK(test, pagestand_started(pages_with(PAGES_KEYS)));
    CHECK_EQ_U64(test, pagestand_errors(), 0);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 10);
    CHECK_EQ_U64(test, pagestand_get("/", "page01"), 200);
    CHECK_EQ_U64(test, vault_get("GET /keys", "wrong_audience"), 200);
    CHECK_EQ_U64(test, pagestand_get("/", "wrong_audience"), 401);
    CHECK_EQ_U64(test, vault_get("GET /keys", "page01"), 401);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fix_sim.keys_port, 0);
    CHECK_EQ_U64(test, fix_sim.pages_port, 0);
}

static void pages_keep_run(void) {
    pages_kept_count = hostsim_line_count(&fix_sim);
    pages_kept_ms = hostsim_now(&fix_sim);
    for (uint32_t index = 0; index < pages_kept_count && index < PAGES_KEPT; index++) {
        memcpy(pages_kept[index], hostsim_line_at(&fix_sim, index)->text, HOSTSIM_LINE_BYTES);
    }
}

static void check_same_run(ctest_t *test) {
    CHECK_EQ_U64(test, hostsim_line_count(&fix_sim), pages_kept_count);
    CHECK_EQ_U64(test, hostsim_now(&fix_sim), pages_kept_ms);
    for (uint32_t index = 0; index < pages_kept_count && index < PAGES_KEPT; index++) {
        CHECK(test, strcmp(pages_kept[index], hostsim_line_at(&fix_sim, index)->text) == 0);
    }
}

static void t_without_the_lines_nothing_changes(ctest_t *test) {
    CHECK(test, pagestand_ready(""));
    fix_root.club_page = NULL;
    CHECK(test, vault_started());
    pages_keep_run();
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    pages_kept_file = pages_records();
    CHECK(test, pages_kept_count > 0 && pages_kept_file > 0 && pages_kept_file != UINT64_MAX);
    CHECK(test, pagestand_ready("") && vault_started());
    check_same_run(test);
    CHECK_EQ_U64(test, pagestand_errors(), 0);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 8);
    CHECK_EQ_U64(test, fix_sim.memory.pages.table_count, 0);
    CHECK_EQ_U64(test, pagestand_book.told + pagestand_book.asked_owner, 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "page"), 0);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, pages_records(), pages_kept_file);
}

static void t_a_program_without_pages_ignores_the_lines(ctest_t *test) {
    CHECK(test, pagestand_ready(pagestand_lines));
    fix_root.club_page = NULL;
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, pagestand_errors(), 0);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 8);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "page"), 0);
    check_no_pages(test);
}

typedef struct pages_case {
    const char *lines;
    const char *said;
} pages_case;

static const pages_case PAGES_CASES[] = {
    {"PAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_PORT=18101\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_LINKS=site=https://www.example.org\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_BLOCKS=on\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n"
     "PAGE_LINKS=site:boss=https://www.example.org\n",
     "PAGE_LINKS asks for a need that is not known"},
    {"PAGE_NOTE=Practice\n",
     "PAGE_PORT, PAGE_ORIGIN and PAGE_AUDIENCE belong together"},
    {"PAGE_PORT=8080\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
     "PAGE_PORT is used by another part of this server or is no port"},
    {"PAGE_PORT=1023\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
     "PAGE_PORT is used by another part of this server or is no port"},
    {"PAGE_PORT=18101\nPAGE_ORIGIN=http://club.example.org\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
     "PAGE_ORIGIN must be https and an address of its own"},
    {"PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org/\nPAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n",
     "PAGE_ORIGIN must be https and an address of its own"},
    {"PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=3a9f0c71d2e84b65a0f1c3d5e7b92864\n",
     "PAGE_AUDIENCE must be the audience of the page's own sign-in"},
};

static void check_case(ctest_t *test, const pages_case *line) {
    CHECK(test, pagestand_ready(line->lines));
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, pagestand_errors(), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: no page server: "), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, line->said), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "example.org"), 0);
    CHECK_EQ_U64(test, fix_sim.memory.loop.config.driver_count, 8);
    check_no_pages(test);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_a_wrong_line_is_named_and_the_server_runs_on(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof PAGES_CASES / sizeof PAGES_CASES[0]; index++) check_case(test, &PAGES_CASES[index]);
}

static void t_a_line_of_the_key_page_is_not_free_for_the_pages(ctest_t *test) {
    CHECK(test, pagestand_ready("KEYS_ORIGIN=https://club.example.org\n"
                                "PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=00\n"));
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "no page server: PAGE_ORIGIN must be https and an address of its own"), 1);
    CHECK(test, pagestand_ready("KEYS_PORT=18101\nPAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=00\n"));
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "no page server: PAGE_PORT is used by another part of this server or is no port"), 1);
}

static void t_of_two_equal_ports_neither_page_opens(ctest_t *test) {
    CHECK(test, pagestand_ready("KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=18101\nKEYS_ORIGIN=https://keys.example.org\n"
                                "KEYS_AUDIENCE=0b8c7d6e5f4a39281706f5e4d3c2b1a0\nPAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\n"
                                "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n"));
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "no page server: PAGE_PORT is used by another part of this server or is no port"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "no key page: KEYS_PORT must be"), 1);
    CHECK_EQ_U64(test, fix_sim.keys_port, 0);
    CHECK_EQ_U64(test, fix_sim.pages_port, 0);
}

static void t_good_links_and_the_note_reach_the_program(ctest_t *test) {
    CHECK(test, pagestand_started(pages_with("PAGE_LINKS=site=https://www.example.org/;keys=https://keys.example.org\nPAGE_NOTE=Practice only.\n")));
    CHECK_EQ_U64(test, pagestand_errors(), 0);
    CHECK_EQ_U64(test, pagestand_book.link_count, 2);
    CHECK_EQ_STR(test, pagestand_book.links[0], "site https://www.example.org/");
    CHECK_EQ_STR(test, pagestand_book.links[1], "keys https://keys.example.org");
    CHECK_EQ_STR(test, pagestand_book.note, "Practice only.");
}

static void t_a_bad_link_or_note_is_left_out_and_the_pages_run(ctest_t *test) {
    CHECK(test, pagestand_started(pages_with("PAGE_LINKS=site=http://www.example.org;zz=https://b.example;staff=https://s.example.org\nPAGE_NOTE=a\tb\n")));
    CHECK_EQ_U64(test, pagestand_errors(), 3);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: PAGE_LINKS: the link site is left out"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: PAGE_LINKS: the link 2 is left out"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: PAGE_NOTE is left out"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "zz"), 0);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "no page server"), 0);
    CHECK_EQ_U64(test, pagestand_book.link_count, 1);
    CHECK_EQ_STR(test, pagestand_book.links[0], "staff https://s.example.org");
    CHECK_EQ_STR(test, pagestand_book.note, "");
    CHECK_EQ_U64(test, pagestand_get("/", "page01"), 200);
}

static void t_the_audience_of_the_key_page_is_not_free_for_the_pages(ctest_t *test) {
    CHECK(test, pagestand_ready(pages_with("KEYS_DIR=/srv/hostsim-keys\nKEYS_PORT=18100\nKEYS_ORIGIN=https://keys.example.org\n"
                                           "KEYS_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n")));
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "no page server: PAGE_AUDIENCE must be the audience of the page's own sign-in"), 1);
    CHECK_EQ_U64(test, fix_sim.pages_port, 0);
    CHECK_EQ_U64(test, fix_sim.keys_port, 18100);
}

static void t_a_program_that_cannot_name_an_owner_opens_no_port(ctest_t *test) {
    static root_club_page without;
    without = pagestand_page;
    without.owned = NULL;
    CHECK(test, pagestand_ready(pagestand_lines));
    fix_root.club_page = &without;
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, pagestand_errors(), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: no page server: no owner is set"), 1);
    CHECK(test, pages_memory_empty());
    check_no_pages(test);
}

static uint32_t pages_accepted(uint32_t count) {
    uint32_t accepted = 0;
    for (uint32_t client = 1; client <= count; client++) accepted += hostsim_client_of(&fix_sim, client)->accepted ? 1u : 0u;
    return accepted;
}

static void t_a_full_page_listener_does_not_hold_up_the_connector(ctest_t *test) {
    const hostsim_client *caller;
    uint32_t client;
    CHECK(test, pagestand_started(pagestand_lines));
    fix_sim.client_count = 0;
    for (uint32_t silent = 0; silent < 11; silent++) {
        client = hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), "GET / HTTP/1.1\r\n", 16);
        CHECK(test, hostsim_client_pages(&fix_sim, client));
    }
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 200), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, pages_accepted(11), 8);
    client = fix_call(hostsim_now(&fix_sim), "caller01");
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 200), HOSTSIM_RUNNING);
    caller = hostsim_client_of(&fix_sim, client);
    CHECK(test, caller != NULL && caller->accepted);
    CHECK_EQ_U64(test, caller->accepted_ms, caller->arrive_ms);
    CHECK(test, fix_answer_has(client, "present 1 verdict 00 email caller01@example.org"));
    CHECK_EQ_U64(test, pages_accepted(11), 8);
}

static void t_without_an_owner_the_port_stays_shut(ctest_t *test) {
    CHECK(test, pagestand_ready(pagestand_lines));
    pagestand_book.owned = false;
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, pagestand_errors(), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: no page server: no owner is set"), 1);
    CHECK(test, pages_memory_empty());
    check_no_pages(test);
}

static void t_a_taken_port_is_said_and_the_server_runs_on(ctest_t *test) {
    CHECK(test, pagestand_ready(pagestand_lines));
    fix_sim.pages_port_in_use = true;
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, pagestand_errors(), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "hostsim: no page server: cannot listen on the port of PAGE_PORT"), 1);
    CHECK(test, pages_memory_empty());
    check_no_pages(test);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

static void t_the_port_opens_after_the_replay(ctest_t *test) {
    CHECK(test, pagestand_started(pages_with(PAGES_KEYS)));
    CHECK_EQ_U64(test, pagestand_book.received_at_open, 0);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    fix_sim.client_count = 0;
    CHECK(test, vault_started());
    CHECK_EQ_U64(test, pagestand_book.asked_owner, 2);
    CHECK(test, pagestand_book.received_at_open > 0);
    CHECK_EQ_U64(test, pagestand_book.port_at_open, 0);
    CHECK_EQ_U64(test, pagestand_book.keys_port_at_open, 18100);
    CHECK_EQ_U64(test, fix_sim.pages_port, 18101);
}

static void t_a_stop_closes_open_connections_at_once(ctest_t *test) {
    uint32_t client;
    CHECK(test, pagestand_started(pagestand_lines));
    client = hostsim_client_at(&fix_sim, hostsim_now(&fix_sim), "GET / HTTP/1.1\r\n", 16);
    CHECK(test, hostsim_client_pages(&fix_sim, client));
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 200), HOSTSIM_RUNNING);
    CHECK(test, hostsim_client_of(&fix_sim, client)->accepted && !hostsim_client_of(&fix_sim, client)->closed);
    CHECK(test, !pages_memory_empty());
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, hostsim_client_of(&fix_sim, client)->closed);
    CHECK_EQ_U64(test, fix_sim.pages_port, 0);
    CHECK(test, pages_memory_empty());
}

static void t_the_pages_answer_again_after_a_restart(ctest_t *test) {
    CHECK(test, pagestand_started(pagestand_lines));
    CHECK_EQ_U64(test, pagestand_get("/", "page01"), 200);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    fix_sim.client_count = 0;
    CHECK(test, vault_started() && vault_connector_answers());
    CHECK_EQ_U64(test, pagestand_get("/look?wide=412&line=38&at=/", "page01"), 200);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK(test, fix_replays_same());
}

static void t_the_viewer_of_the_settings_looks_through_the_whole_server(ctest_t *test) {
    CHECK(test, pagestand_started(pages_with("PAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n")));
    CHECK_EQ_U64(test, pagestand_errors(), 0);
    CHECK_EQ_U64(test, pagestand_get("/", "service_reader"), 401);
    fix_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK_EQ_U64(test, pagestand_get("/", "service_reader"), 403);
    fix_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    CHECK_EQ_U64(test, pagestand_get("/look?wide=412&line=38&at=/", "service_reader"), 200);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, ": look 1"), 1);
    CHECK_EQ_U64(test, hostsim_said(&fix_sim, "0123456789abcdef"), 0);
}

static void t_without_a_viewer_line_nobody_is_a_viewer(ctest_t *test) {
    CHECK(test, pagestand_started(pagestand_lines));
    CHECK(test, fix_sim.memory.pages.server.config.signin.site.viewer == NULL);
    fix_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK_EQ_U64(test, pagestand_get("/look?wide=412&line=38&at=/", "service_reader"), 403);
}

CTEST_SUITE("hostsim_pages",
            {"the_pages_answer_on_their_own_port_beside_the_connector", t_the_pages_answer_on_their_own_port_beside_the_connector},
            {"pages_and_keys_run_beside_each_other", t_pages_and_keys_run_beside_each_other},
            {"without_the_lines_nothing_changes", t_without_the_lines_nothing_changes},
            {"a_program_without_pages_ignores_the_lines", t_a_program_without_pages_ignores_the_lines},
            {"a_wrong_line_is_named_and_the_server_runs_on", t_a_wrong_line_is_named_and_the_server_runs_on},
            {"a_line_of_the_key_page_is_not_free_for_the_pages", t_a_line_of_the_key_page_is_not_free_for_the_pages},
            {"of_two_equal_ports_neither_page_opens", t_of_two_equal_ports_neither_page_opens},
            {"good_links_and_the_note_reach_the_program", t_good_links_and_the_note_reach_the_program},
            {"a_bad_link_or_note_is_left_out_and_the_pages_run", t_a_bad_link_or_note_is_left_out_and_the_pages_run},
            {"the_audience_of_the_key_page_is_not_free_for_the_pages", t_the_audience_of_the_key_page_is_not_free_for_the_pages},
            {"a_program_that_cannot_name_an_owner_opens_no_port", t_a_program_that_cannot_name_an_owner_opens_no_port},
            {"a_full_page_listener_does_not_hold_up_the_connector", t_a_full_page_listener_does_not_hold_up_the_connector},
            {"without_an_owner_the_port_stays_shut", t_without_an_owner_the_port_stays_shut},
            {"a_taken_port_is_said_and_the_server_runs_on", t_a_taken_port_is_said_and_the_server_runs_on},
            {"the_port_opens_after_the_replay", t_the_port_opens_after_the_replay},
            {"a_stop_closes_open_connections_at_once", t_a_stop_closes_open_connections_at_once},
            {"the_viewer_of_the_settings_looks_through_the_whole_server", t_the_viewer_of_the_settings_looks_through_the_whole_server},
            {"without_a_viewer_line_nobody_is_a_viewer", t_without_a_viewer_line_nobody_is_a_viewer},
            {"the_pages_answer_again_after_a_restart", t_the_pages_answer_again_after_a_restart})
