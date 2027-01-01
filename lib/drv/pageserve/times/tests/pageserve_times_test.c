#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"
#include "lib/io/reqtime/reqtime.h"
#include "lib/sim/hostsim/hostsim.h"

static const int64_t NANOS = 1000;

static reqtime times;
static posix_clock_t clock;
static posix_fs_t folder;
static int64_t micros;

static int64_t read_clock(void *context, int clock_id, int64_t *sec, int64_t *nsec) {
    (void)context;
    *sec = clock_id == POSIX_CLOCK_REALTIME ? PAGESERVE_KIT_NOW : 1;
    micros++;
    *nsec = micros * NANOS;
    return 0;
}

static const posix_clock_sys_t CLOCK = {.gettime = read_clock};

static bool measured_start(void) {
    const reqtime_config config = {.clock = &clock, .files = &folder, .limits = {.day_bytes = REQTIME_DAY_BYTES}};
    micros = 0;
    if (!pageserve_kit_start() || !posix_clock_init(&clock, &CLOCK, NULL) || !reqtime_init(&times, &config)) return false;
    plis_times(pageserve_kit_driver.config.listener, reqtime_listen(&times, TIMEROW_PAGE));
    return true;
}

static void page_row(ctest_t *test, uint32_t place, const char *name, uint16_t status) {
    const timerow *row = &times.store.rows[place];
    CHECK(test, place < times.store.held);
    CHECK_EQ_U64(test, row->kind, TIMEROW_PAGE);
    CHECK_EQ_U64(test, row->status, status);
    CHECK(test, core_str_eq((core_str_t){row->name, row->name_bytes}, core_str_from_cstr(name)));
}

static void drained(void) {
    pageserve_kit_turns(4);
    pageserve_kit_wait(PAGESERVE_DRAIN_MS);
    pageserve_kit_turns(4);
}

static void t_a_page_leaves_a_row_with_its_name(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.page = "nights";
    CHECK(test, pageserve_kit_look("/nights") != NULL);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, times.store.held, 1);
    page_row(test, 0, "nights", 200);
    CHECK_EQ_U64(test, times.store.rows[0].ended, TIMEROW_WHOLE);
    CHECK(test, times.store.rows[0].wait_us > 0 && times.store.rows[0].own_us > 0);
}

static void t_a_page_that_failed_has_a_name_too(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.page = "nights";
    pageserve_kit_asked.ends = PAGESERVE_FAILED;
    CHECK(test, pageserve_kit_look("/nights") != NULL);
    drained();
    page_row(test, 0, "nights", 503);
}

static void t_a_page_that_never_begins_is_no_page_of_the_program(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.refuses = true;
    CHECK(test, pageserve_kit_look("/someone.s-page") != NULL);
    drained();
    CHECK_EQ_U64(test, times.store.held, 1);
    CHECK(test, times.store.rows[0].status >= 400);
    CHECK(test, times.store.rows[0].name_bytes == 0 || times.store.rows[0].name[0] == 'o');
}

static void t_a_page_that_waits_for_another_tells_its_wait(ctest_t *test) {
    CHECK(test, measured_start());
    pageserve_kit_asked.page = "a";
    pageserve_kit_asked.steps_needed = 20;
    pageserve_kit_open_places(1);
    CHECK(test, pageserve_kit_look("/a") != NULL && pageserve_kit_look("/b") != NULL);
    pageserve_kit_turns(60);
    CHECK_EQ_U64(test, times.store.held, 2);
    CHECK(test, times.store.rows[1].wait_us > times.store.rows[0].wait_us);
}

static const char ONE_TAP[] = "Felt: 77.0.12.15.140.0.0.171.1.2.0\r\n";

static pageserve_kit_client *asked_with(const char *method, const char *target, const char *extra) {
    pageserve_kit_ask ask = pageserve_kit_get(target);
    pageserve_kit_client *client;
    ask.method = method;
    ask.origin = strcmp(method, "GET") == 0 ? NULL : pageserve_kit_origin;
    ask.extra = extra;
    client = pageserve_kit_send(&ask);
    pageserve_kit_turns(4);
    if (client != NULL) client->gone = true;
    drained();
    return client;
}

static uint32_t taps_held(void) {
    uint32_t taps = 0;
    for (uint32_t place = 0; place < times.store.held; place++) taps += times.store.rows[place].layout == TIMEROW_LAYOUT_TAP ? 1u : 0u;
    return taps;
}

static bool number_told(const pageserve_kit_client *client, int64_t number) {
    char line[64];
    (void)snprintf(line, sizeof line, "\r\nRequest-Number: %" PRId64 "\r\n", number);
    return pageserve_kit_says(client, line);
}

static const timerow *last_row(void) {
    return &times.store.rows[times.store.held - 1u];
}

static bool press_begins(void *context, const pageserve_press *press) {
    (void)context;
    (void)press;
    return true;
}

static pageserve_step press_ends(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    (void)context;
    answer->handle = *handle;
    core_buf_put_str(answer->text, core_str_from_cstr("{}"));
    return PAGESERVE_DONE;
}

static void press_drops(void *context, const pageserve_press_handle *handle) {
    (void)context;
    (void)handle;
}

static const pageserve_presses_ops press_ops = {.begin = press_begins, .step = press_ends, .drop = press_drops};

static const pageserve_kit_client *pressed(void) {
    static const char HEADERS[] = "Content-Type: application/json\r\nContent-Length: 42\r\n";
    static const char BODY[] = "{\"yes\":\"00112233445566778899aabbccddeeff\"}";
    pageserve_kit_ask ask = pageserve_kit_get("/press");
    pageserve_kit_client *client;
    pageserve_kit_driver.config.presses = (pageserve_presses){.context = NULL, .ops = &press_ops};
    ask.method = "POST";
    ask.origin = pageserve_kit_origin;
    ask.extra = HEADERS;
    client = pageserve_kit_send(&ask);
    if (client == NULL || !pageserve_kit_feed(client, BODY, sizeof BODY - 1u)) return NULL;
    pageserve_kit_turns(6);
    client->gone = true;
    drained();
    return client;
}

static void t_a_look_tells_the_number_of_its_row(ctest_t *test) {
    const pageserve_kit_client *client;
    CHECK(test, measured_start());
    client = asked_with("GET", "/look?at=/&wide=412&line=38", NULL);
    CHECK_EQ_U64(test, times.store.held, 1);
    CHECK(test, last_row()->began_us > 0 && number_told(client, last_row()->began_us));
    CHECK(test, pageserve_kit_says(client, "\r\nContent-Type: text/plain; charset=utf-8\r\n"));
    client = asked_with("GET", "/look?at=/a&wide=1&line=38", NULL);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 400);
    CHECK(test, number_told(client, last_row()->began_us));
}

static void t_a_press_tells_the_number_of_its_row(ctest_t *test) {
    const pageserve_kit_client *client;
    CHECK(test, measured_start());
    client = pressed();
    CHECK(test, client != NULL && pageserve_kit_status(client) == 200 && pageserve_kit_body_is(client, "{}"));
    CHECK(test, times.store.held == 1 && last_row()->kind == TIMEROW_PRESS && number_told(client, last_row()->began_us));
}

static void t_nothing_else_tells_a_number(ctest_t *test) {
    static const char *const others[] = {"/", "/app/in", "/app/bfd2632829b8/club.js", "/no", "/text"};
    CHECK(test, measured_start());
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, !pageserve_kit_says(asked_with("GET", others[index], NULL), "Request-Number"));
    }
    CHECK(test, !pageserve_kit_says(asked_with("POST", "/receipt", ONE_TAP), "Request-Number"));
}

static void t_without_times_a_look_is_byte_for_byte_as_before(ctest_t *test) {
    static pageserve_kit_client before;
    const pageserve_kit_client *client;
    CHECK(test, pageserve_kit_start());
    before = *asked_with("GET", "/look?at=/&wide=412&line=38", NULL);
    CHECK(test, pageserve_kit_status(&before) == 200 && !pageserve_kit_says(&before, "Request-Number"));
    client = asked_with("GET", "/look?at=/&wide=412&line=38", ONE_TAP);
    CHECK_EQ_MEM(test, client->output, client->out_len, before.output, before.out_len);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("POST", "/receipt", ONE_TAP)), 404);
    CHECK(test, measured_start());
    client = asked_with("GET", "/look?at=/&wide=412&line=38", ONE_TAP);
    CHECK(test, core_str_eq(pageserve_kit_body(client), pageserve_kit_body(&before)));
}

static void t_what_a_page_felt_is_kept_beside_the_requests(ctest_t *test) {
    unsigned char bytes[TIMEROW_BYTES];
    timetap tap;
    CHECK(test, measured_start());
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("GET", "/look?at=/&wide=412&line=38", ONE_TAP)), 200);
    CHECK(test, times.store.held == 2 && taps_held() == 1);
    memcpy(bytes, &times.store.rows[0], sizeof bytes);
    CHECK(test, timetap_read(bytes, &tap));
    CHECK(test, tap.numbers[0] == 0 && tap.reacted_ms == 12 && tap.sent_ms[0] == 15 && tap.answered_ms[0] == 140 && tap.drawn_ms == 171);
    CHECK_EQ_U64(test, tap.kind, TIMETAP_GO);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("POST", "/receipt", ONE_TAP)), 200);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("POST", "/receipt", "Content-Length: 0\r\nFelt: 78.0.1.1.1.0.0.1.1.1.0\r\n")), 200);
    CHECK_EQ_U64(test, taps_held(), 3);
}

static bool last_tap(timetap *tap) {
    unsigned char bytes[TIMEROW_BYTES];
    for (uint32_t place = times.store.held; place > 0; place--) {
        if (times.store.rows[place - 1u].layout != TIMEROW_LAYOUT_TAP) continue;
        memcpy(bytes, &times.store.rows[place - 1u], sizeof bytes);
        return timetap_read(bytes, tap);
    }
    return false;
}

static void t_a_tap_counts_with_its_links_without_them_and_with_wrong_ones(ctest_t *test) {
    static const char *const same[] = {"", "Felt-Links: a\r\n", "Felt-Links: 1.2.3.4.5.6,1.2.3.4.5.6\r\n",
                                       "Felt-Links: 1.2.3.4.5.6\r\nFelt-Links: 1.2.3.4.5.6\r\n", "Felt-Later: 1.2.3\r\n"};
    static const uint32_t links[TIMETAP_LINKS] = {4200, 2, 3, 9, 10, 1014};
    static const uint32_t none[TIMETAP_LINKS] = {0};
    static char header[192];
    timetap tap;
    CHECK(test, measured_start());
    for (size_t index = 0; index < sizeof same / sizeof same[0]; index++) {
        (void)snprintf(header, sizeof header, "%s%s", ONE_TAP, same[index]);
        CHECK_EQ_U64(test, pageserve_kit_status(asked_with("GET", "/look?at=/&wide=412&line=38", header)), 200);
        CHECK(test, taps_held() == index + 1u && last_tap(&tap));
        CHECK(test, tap.drawn_ms == 171 && memcmp(tap.links_ms, none, sizeof none) == 0);
    }
    (void)snprintf(header, sizeof header, "felt-links: 4200.2.3.9.10.1014\r\n%s", ONE_TAP);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("POST", "/receipt", header)), 200);
    CHECK(test, last_tap(&tap) && tap.drawn_ms == 171 && memcmp(tap.links_ms, links, sizeof links) == 0);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("GET", "/look?at=/&wide=412&line=38", "Felt-Links: 1.2.3.4.5.6\r\n")), 200);
    CHECK_EQ_U64(test, taps_held(), sizeof same / sizeof same[0] + 1u);
}

static void is_person(uint32_t number) {
    pageserve_kit_asked.person = (pageserve_person){.number = number, .standing = PAGESERVE_KNOWN};
}

static int64_t given_number(void) {
    (void)asked_with("GET", "/look?at=/&wide=412&line=38", NULL);
    return last_row()->began_us;
}

static bool number_kept(int64_t first, int64_t second, int64_t want_first, int64_t want_second) {
    static char header[128];
    unsigned char bytes[TIMEROW_BYTES];
    uint32_t before = times.store.held;
    timetap tap;
    (void)snprintf(header, sizeof header, "Felt: %" PRId64 ".%" PRId64 ".12.15.140.0.0.171.1.2.0\r\n", first, second);
    (void)asked_with("GET", "/look?at=/&wide=412&line=38", header);
    if (times.store.held != before + 2u) return false;
    memcpy(bytes, &times.store.rows[before], sizeof bytes);
    return timetap_read(bytes, &tap) && tap.numbers[0] == want_first && tap.numbers[1] == want_second && tap.drawn_ms == 171;
}

static void t_a_number_counts_only_from_the_person_who_got_it(ctest_t *test) {
    int64_t mine;
    int64_t theirs;
    CHECK(test, measured_start());
    is_person(41);
    mine = given_number();
    is_person(42);
    theirs = given_number();
    CHECK(test, number_kept(theirs, mine, theirs, 0));
    CHECK(test, number_kept(mine, theirs, 0, theirs));
    CHECK(test, number_kept(5, theirs, 0, theirs));
    is_person(41);
    CHECK(test, number_kept(mine, 0, mine, 0));
    CHECK(test, number_kept(theirs, 0, 0, 0));
}

static void t_a_number_is_forgotten_after_a_thousand_others(ctest_t *test) {
    int64_t mine;
    CHECK(test, measured_start());
    is_person(41);
    mine = given_number();
    for (uint64_t other = 1; other < PAGESERVE_NUMBERS; other++) pageserve_given_add(&pageserve_kit_driver.given, other, 42);
    CHECK(test, number_kept(mine, 0, mine, 0));
    CHECK(test, number_kept(mine, 0, 0, 0));
}

static void t_a_wrong_felt_costs_the_look_nothing(ctest_t *test) {
    static const char *const wrong[] = {"Felt: \r\n", "Felt: a\r\n", "Felt: 77.0.12\r\n", "Felt: 77.0.12.15.140.0.0.171.9.2.0\r\n",
                                        "Felt: 1.0.0.0.0.0.0.0.1.1.0\r\nFelt: 2.0.0.0.0.0.0.0.1.1.0\r\n"};
    CHECK(test, measured_start());
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        CHECK_EQ_U64(test, pageserve_kit_status(asked_with("GET", "/look?at=/&wide=412&line=38", wrong[index])), 200);
    }
    CHECK_EQ_U64(test, taps_held(), 0);
}

static void t_a_receipt_is_checked_like_every_change(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/receipt");
    CHECK(test, measured_start());
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("GET", "/receipt", ONE_TAP)), 405);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("POST", "/receipt", "Content-Length: 1\r\nFelt: 1.0.0.0.0.0.0.0.1.1.0\r\n")), 413);
    CHECK_EQ_U64(test, pageserve_kit_status(asked_with("POST", "/receipt?a", ONE_TAP)), 404);
    ask.method = "POST";
    ask.extra = ONE_TAP;
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
    ask.origin = pageserve_kit_origin;
    ask.token = NULL;
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 401);
    ask.token = pageserve_kit_token("page01");
    pageserve_kit_asked.person.standing = PAGESERVE_LEFT;
    CHECK_EQ_U64(test, pageserve_kit_told(&ask), 403);
    CHECK_EQ_U64(test, taps_held(), 0);
}

static void t_sixty_receipts_a_minute_and_the_looks_go_on(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/receipt");
    uint32_t taken = 0;
    CHECK(test, measured_start());
    ask.method = "POST";
    ask.origin = pageserve_kit_origin;
    ask.extra = ONE_TAP;
    while (taken < 90 && pageserve_kit_told(&ask) == 200) taken++;
    CHECK_EQ_U64(test, taken, PAGESERVE_RECEIPTS);
    CHECK_EQ_U64(test, taps_held(), PAGESERVE_RECEIPTS);
    CHECK_EQ_U64(test, pageserve_kit_told_target("/look?at=/&wide=412&line=38"), 200);
}

static void t_the_login_that_only_looks_feels_nothing(ctest_t *test) {
    static core_str_t named;
    pageserve_kit_ask ask = pageserve_kit_get("/look?at=/&wide=412&line=38");
    const pageserve_kit_client *client;
    CHECK(test, measured_start());
    pageserve_kit_driver.config.signin.site.token.audience = hostsim_setting("audience");
    named = hostsim_setting("reader_client_id");
    pageserve_kit_driver.config.signin.site.viewer = &named;
    ask.token = pageserve_kit_token("service_reader");
    ask.extra = ONE_TAP;
    client = pageserve_kit_send(&ask);
    pageserve_kit_turns(4);
    CHECK_EQ_U64(test, pageserve_kit_status(client), 200);
    CHECK(test, !pageserve_kit_says(client, "Request-Number"));
    CHECK(test, times.store.held == 1 && taps_held() == 0);
}

CTEST_SUITE("pageserve_times",
            {"a_look_tells_the_number_of_its_row", t_a_look_tells_the_number_of_its_row},
            {"a_press_tells_the_number_of_its_row", t_a_press_tells_the_number_of_its_row},
            {"nothing_else_tells_a_number", t_nothing_else_tells_a_number},
            {"without_times_a_look_is_byte_for_byte_as_before", t_without_times_a_look_is_byte_for_byte_as_before},
            {"what_a_page_felt_is_kept_beside_the_requests", t_what_a_page_felt_is_kept_beside_the_requests},
            {"a_tap_counts_with_its_links_without_them_and_with_wrong_ones", t_a_tap_counts_with_its_links_without_them_and_with_wrong_ones},
            {"a_number_counts_only_from_the_person_who_got_it", t_a_number_counts_only_from_the_person_who_got_it},
            {"a_number_is_forgotten_after_a_thousand_others", t_a_number_is_forgotten_after_a_thousand_others},
            {"a_wrong_felt_costs_the_look_nothing", t_a_wrong_felt_costs_the_look_nothing},
            {"a_receipt_is_checked_like_every_change", t_a_receipt_is_checked_like_every_change},
            {"sixty_receipts_a_minute_and_the_looks_go_on", t_sixty_receipts_a_minute_and_the_looks_go_on},
            {"the_login_that_only_looks_feels_nothing", t_the_login_that_only_looks_feels_nothing},
            {"a_page_leaves_a_row_with_its_name", t_a_page_leaves_a_row_with_its_name},
            {"a_page_that_failed_has_a_name_too", t_a_page_that_failed_has_a_name_too},
            {"a_page_that_never_begins_is_no_page_of_the_program", t_a_page_that_never_begins_is_no_page_of_the_program},
            {"a_page_that_waits_for_another_tells_its_wait", t_a_page_that_waits_for_another_tells_its_wait})
