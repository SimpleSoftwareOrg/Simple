#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/mediaserve/tests/porter.h"
#include "lib/drv/root/tests/fixture.h"

enum { HOUSE = 1, ROWS = 8, ASK_AT_TURN = 2, TURNS = 40, WORDS = 12, CREDENTIALS_BYTES = 512 };

static const ev_system *systems[2];
static ev_application application;
static root_binding rows[FX_BINDINGS + ROWS];
static plis_t media_listener;
static plis_sys_t shut_table;
static porter_client *asked;
static const char *target;
static bool posts;

static const char *const MEDIA_WORDS[WORDS] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080", "--credentials",
                                               "/etc/demo/credentials", "--media-port", "18090", "--media-origin",
                                               "https://media.example.com"};
static const uint16_t MEDIA_KINDS[ROWS] = {KIND_ASKED, KIND_SENT, KIND_ANSWER, KIND_SERVE, KIND_REVOKED,
                                             KIND_FINISHED, KIND_SWEEP, EV_KIND_STEP_REFUSED};
static const char PAGE[] = "<!doctype html><title>Root media</title>";
static const char SCRIPT[] = "'use strict';";

static bool same_credentials(void) {
    static char text[CREDENTIALS_BYTES];
    const media_site *site = mediakit_site();
    int wrote = snprintf(text, sizeof text, "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\n", (int)site->token.issuer.len,
                         site->token.issuer.ptr, (int)site->token.audience.len, site->token.audience.ptr);
    return wrote > 0 && wrote < CREDENTIALS_BYTES && fx_write_credentials(text);
}

static void bind_media(void) {
    memcpy(rows, fx_bindings, sizeof fx_bindings);
    for (uint16_t index = 0; index < ROWS; index++) {
        rows[fx_config.binding_count] = (root_binding){.system = HOUSE, .kind = MEDIA_KINDS[index], .driver = ROOT_DRIVER_MEDIA};
        fx_config.binding_count++;
    }
    fx_config.bindings = rows;
    fx_config.media_page = (mserve_text){.bytes = mediakit_bytes(PAGE), .len = sizeof PAGE - 1u};
    fx_config.media_script = (mserve_text){.bytes = mediakit_bytes(SCRIPT), .len = sizeof SCRIPT - 1u};
}

static void ask_once(uint32_t turn) {
    if (turn != ASK_AT_TURN) return;
    asked = posts ? porter_post(target, "{\"kind\":\"image\",\"scope\":\"case\",\"case\":7,\"bytes\":9}") : porter_get(target, NULL);
}

static const fx_turn_ops ask_once_ops = {.on_turn = ask_once};

static bool prepare(void) {
    root_fx_reset();
    if (!porter_start()) return false;
    porter_net_reset();
    systems[0] = fx_application.systems[0];
    systems[HOUSE] = porter_application.systems[0];
    application = (ev_application){.name = "rootmedia", .systems = systems, .system_count = 2};
    fx_serving = &application;
    fx_media_files = mediakit_files();
    fx_initial.keys = *mediakit_keys();
    simclock_wall_set(&fx_clock, MEDIAKIT_NOW, 0);
    bind_media();
    asked = NULL;
    posts = false;
    target = "/media/1";
    fx_on_turn = &ask_once_ops;
    fx_world.media_listener = &media_listener;
    return plis_init(&media_listener, porter_net(), NULL) && same_credentials();
}

static int32_t serve_media(void) {
    fx_turns_left = TURNS;
    ((evhost_config *)(uintptr_t)fx_config.host)->application = fx_serving;
    return fx_run_words(MEDIA_WORDS, WORDS);
}

static void t_a_photo_is_served_through_the_whole_root(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving media on http://127.0.0.1:18090/media"));
    CHECK(test, asked != NULL && porter_says(asked, "HTTP/1.1 200 OK\r\n"));
    CHECK(test, asked != NULL && porter_holds(asked, PORTER_PHOTO, 0, PORTER_PHOTO_BYTES));
    CHECK_EQ_U64(test, porter_book.asked, 1);
    CHECK_EQ_U64(test, porter_book.sent, 1);
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_WHOLE);
    CHECK(test, !fx_memory.media.listening);
}

static void t_the_page_is_the_one_the_program_gives(ctest_t *test) {
    const unsigned char *body = NULL;
    CHECK(test, prepare());
    target = "/media";
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, asked == NULL ? 0 : porter_body(asked, &body), sizeof PAGE - 1u);
    CHECK(test, body != NULL && memcmp(body, PAGE, sizeof PAGE - 1u) == 0);
    CHECK_EQ_U64(test, porter_book.asked, 0);
}

static void t_rows_without_a_media_port_open_nothing(ctest_t *test) {
    CHECK(test, prepare());
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_opens, 3);
    CHECK(test, !fx_said("media"));
    CHECK(test, asked != NULL && !asked->accepted);
}

static void t_a_media_port_without_rows_opens_nothing(ctest_t *test) {
    CHECK(test, prepare());
    fx_serving = &fx_application;
    fx_config.binding_count -= ROWS;
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, fx_opens, 3);
    CHECK(test, !fx_said("media"));
}

static void check_still_serving(ctest_t *test) {
    CHECK(test, fx_said("serving http://127.0.0.1:8080"));
    CHECK(test, fx_front.book.ticks > 0);
    CHECK_EQ_U64(test, fx_turns, TURNS + 1);
}

static void check_no_files(ctest_t *test) {
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK(test, fx_said_error("demo: cannot use the media directory, so no media file can be served: /srv/demo/media"));
    CHECK(test, asked != NULL && porter_says(asked, "HTTP/1.1 404 Not Found\r\n"));
    CHECK_EQ_U64(test, porter_book.last_outcome, UPLOAD_SENT_MISSING);
    check_still_serving(test);
}

static void t_a_media_directory_that_does_not_open_stops_nobody(ctest_t *test) {
    CHECK(test, prepare());
    fx_refused_place = ROOT_PLACE_MEDIA;
    check_no_files(test);
}

static void t_a_media_directory_that_cannot_be_listed_stops_nobody(ctest_t *test) {
    CHECK(test, prepare());
    CHECK(test, mediakit_fault(SIMFS_FAULT_DIE, 1));
    CHECK(test, !mediakit_put_file(core_str_from_cstr("last"), mediakit_bytes(PAGE), sizeof PAGE));
    check_no_files(test);
}

static int64_t refuse_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    (void)address;
    (void)port;
    return -EADDRINUSE;
}

static void t_a_taken_media_port_stops_nobody(ctest_t *test) {
    CHECK(test, prepare());
    shut_table = *porter_net();
    shut_table.bind = refuse_bind;
    CHECK(test, plis_init(&media_listener, &shut_table, NULL));
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK(test, fx_said_error("demo: cannot listen for media on 127.0.0.1; going on without it"));
    CHECK(test, asked != NULL && !asked->accepted);
    check_still_serving(test);
}

static void t_the_kinds_are_found_by_their_entries(ctest_t *test) {
    const mserve_kinds *kinds = &fx_memory.wiring.media;
    CHECK(test, prepare());
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, kinds->system, HOUSE);
    CHECK_EQ_U64(test, kinds->asked_kind, KIND_ASKED);
    CHECK_EQ_U64(test, kinds->sent_kind, KIND_SENT);
    CHECK_EQ_U64(test, kinds->answer_kind, KIND_ANSWER);
    CHECK_EQ_U64(test, kinds->serve_kind, KIND_SERVE);
    CHECK_EQ_U64(test, kinds->revoked_kind, KIND_REVOKED);
    CHECK_EQ_U64(test, kinds->finished_kind, KIND_FINISHED);
    CHECK_EQ_U64(test, kinds->sweep_kind, KIND_SWEEP);
}

static uint32_t fate_of(const void *context, const unsigned char *hash) {
    const uint32_t *fate = context;
    (void)hash;
    return *fate;
}

static void t_files_that_no_record_knows_are_counted_and_left(ctest_t *test) {
    static const uint32_t nobody = MSERVE_FATE_UNKNOWN;
    uint32_t finals;
    CHECK(test, prepare());
    finals = mediakit_count().finals;
    fx_config.media_fate = (mserve_fate){.context = &nobody, .look = fate_of};
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, finals, 4);
    CHECK(test, fx_said_error("demo: media files that no record knows, left in place: 4 with 2100252 bytes"));
    CHECK_EQ_U64(test, mediakit_count().finals, finals);
}

static void t_erased_files_are_swept_at_the_start(ctest_t *test) {
    static const uint32_t erased = MSERVE_FATE_ERASED;
    CHECK(test, prepare());
    fx_config.media_fate = (mserve_fate){.context = &erased, .look = fate_of};
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK(test, !fx_said_error("no record knows"));
    CHECK_EQ_U64(test, mediakit_count().finals, 0);
}

static void post_an_upload(void) {
    target = "/media/open";
    posts = true;
}

static void t_uploads_come_with_the_media_port(ctest_t *test) {
    static const uint32_t used = MSERVE_FATE_USED;
    CHECK(test, prepare());
    post_an_upload();
    fx_config.media_fate = (mserve_fate){.context = &used, .look = fate_of};
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, porter_book.asked, 1);
}

static void t_uploads_without_a_media_port_reach_nobody(ctest_t *test) {
    static const uint32_t used = MSERVE_FATE_USED;
    CHECK(test, prepare());
    post_an_upload();
    fx_config.media_fate = (mserve_fate){.context = &used, .look = fate_of};
    CHECK_EQ_I64(test, fx_serve(TURNS), ROOT_EXIT_OK);
    CHECK(test, asked != NULL && !asked->accepted);
    CHECK_EQ_U64(test, porter_book.asked, 0);
}

static void t_uploads_stay_off_when_nobody_tells_the_fate(ctest_t *test) {
    CHECK(test, prepare());
    post_an_upload();
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, porter_status(asked), MEDIA_STATUS_NOT_FOUND);
    CHECK_EQ_U64(test, porter_book.asked, 0);
}

static void t_a_program_without_a_page_does_not_start(ctest_t *test) {
    CHECK(test, prepare());
    fx_config.media_page.len = 0;
    CHECK_EQ_I64(test, serve_media(), ROOT_EXIT_FAILED);
    CHECK(test, fx_said_error("demo: cannot start: the media driver did not initialise"));
}

CTEST_SUITE("root_media",
            {"a_photo_is_served_through_the_whole_root", t_a_photo_is_served_through_the_whole_root},
            {"the_page_is_the_one_the_program_gives", t_the_page_is_the_one_the_program_gives},
            {"rows_without_a_media_port_open_nothing", t_rows_without_a_media_port_open_nothing},
            {"a_media_port_without_rows_opens_nothing", t_a_media_port_without_rows_opens_nothing},
            {"a_media_directory_that_does_not_open_stops_nobody", t_a_media_directory_that_does_not_open_stops_nobody},
            {"a_media_directory_that_cannot_be_listed_stops_nobody", t_a_media_directory_that_cannot_be_listed_stops_nobody},
            {"a_taken_media_port_stops_nobody", t_a_taken_media_port_stops_nobody},
            {"the_kinds_are_found_by_their_entries", t_the_kinds_are_found_by_their_entries},
            {"files_that_no_record_knows_are_counted_and_left", t_files_that_no_record_knows_are_counted_and_left},
            {"erased_files_are_swept_at_the_start", t_erased_files_are_swept_at_the_start},
            {"uploads_come_with_the_media_port", t_uploads_come_with_the_media_port},
            {"uploads_without_a_media_port_reach_nobody", t_uploads_without_a_media_port_reach_nobody},
            {"uploads_stay_off_when_nobody_tells_the_fate", t_uploads_stay_off_when_nobody_tells_the_fate},
            {"a_program_without_a_page_does_not_start", t_a_program_without_a_page_does_not_start})
