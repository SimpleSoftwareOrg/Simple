#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_files.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"
#include "lib/mod/upload/catalog/upload_catalog.h"
#include "systems/house/cases/cases_due/cases_due.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { EVENT_BYTES = 512, TEXT_BYTES = 1024, ARTICLES = 3, READERS = 3, SLOW_BYTES = 300, START_TURNS = 4, SOON_TURNS = 30 };
enum { HALF_DAY_S = 43200, WALL_TO_NOON_S = 7200, TICK_AFTER_S = 60, BEFORE_TICK_S = 4, NIGHT_TURNS = 140 };
enum { OF_STAFF = 0, OF_OWNERS = 1, ARCHIVED = 2 };

static const char *const tokens[READERS] = {"caller01", "caller02", "caller03"};
static const char owner_email[] = "caller01@example.org";
static _Alignas(8) unsigned char event[EVENT_BYTES];
static char arguments[TEXT_BYTES];
static char body[TEXT_BYTES];
static uint32_t articles[ARTICLES];
static uint32_t files[ARTICLES];
static uint64_t conn;

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_HOUSE, name, &found);
    return found == bytes ? state : NULL;
}

static bool sent(uint16_t kind, uint32_t bytes) {
    evhost_input input = {.system = CLUB_HOUSE, .kind = kind, .len = bytes, .payload = event};
    return evhost_push(&club_sim_host.memory.host, &input) == EVHOST_OK && club_files_settled();
}

static bool open_file(uint32_t article) {
    upload_article_asked asked = {.starts = evhost_starts(&club_sim_host.memory.host), .bytes = CLUB_FILES_PHOTO_BYTES,
                                  .article = article, .email_bytes = sizeof owner_email - 1u, .kind = UPLOAD_KIND_IMAGE};
    conn++;
    asked.conn = conn;
    memcpy(event, &asked, sizeof asked);
    memcpy(event + sizeof asked, owner_email, sizeof owner_email - 1u);
    return sent(CASES_UPLOAD_ARTICLE_ASKED, sizeof asked + sizeof owner_email - 1u);
}

static bool finish(uint32_t upload, const uint8_t *hash) {
    upload_finished finished = {.starts = evhost_starts(&club_sim_host.memory.host), .conn = conn, .bytes = CLUB_FILES_PHOTO_BYTES,
                                .upload = upload, .outcome = UPLOAD_PUT_OK, .parts = 1, .type = UPLOAD_TYPE_JPEG};
    memcpy(finished.hash, hash, UPLOAD_HASH_BYTES);
    memcpy(event, &finished, sizeof finished);
    memcpy(event + sizeof finished, hash, UPLOAD_HASH_BYTES);
    return sent(CASES_UPLOAD_FINISHED, sizeof finished + UPLOAD_HASH_BYTES);
}

static uint32_t add_photo(uint32_t article) {
    const cases_media_desk *desk = state_of("cases.desk", sizeof *desk);
    const cases_media_book *book = club_files_book();
    uint32_t upload = 0;
    if (desk == NULL || book == NULL || !open_file(article)) return 0;
    upload = desk->uploads[0].upload;
    if (upload == 0u || !finish(upload, book->hashes[0].hash)) return 0;
    return cases_media_find(book, upload) == NULL ? 0u : upload;
}

static bool add_article(uint32_t place, const char *access) {
    const knowhow_book *book = state_of("knowhow.book", sizeof *book);
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"create\",\"title\":\"Article %u\",\"body\":\"Text.\",\"access\":\"%s\"",
                           (unsigned)place, access);
    if (book == NULL || written <= 0 || !club_files_tool("knowhow", arguments) || book->count != place + 1u) return false;
    articles[place] = book->articles[place].article;
    files[place] = add_photo(articles[place]);
    return files[place] != 0u;
}

static bool change(uint32_t place, const char *action, const char *rest) {
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"article\":%u%s", action, (unsigned)articles[place], rest);
    return written > 0 && club_files_tool("knowhow", arguments);
}

static bool reads_article(uint32_t reader, uint32_t place) {
    hostsim_request request = {.token = hostsim_token(tokens[reader])};
    core_str_t answer = {0};
    uint32_t client = 0;
    int written = snprintf(body, sizeof body,
                           "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"knowhow\","
                           "\"arguments\":{\"action\":\"get\",\"article\":%u}}}", (unsigned)articles[place]);
    if (written <= 0) return false;
    request.body = (core_str_t){body, (size_t)written};
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || !club_files_settled()) return false;
    answer = hostsim_answer_of(&club_sim_host, client);
    club_sim_host.client_count = 0;
    return answer.len > 0u && core_str_find(answer, core_str_from_cstr("\"isError\":true")) == CORE_NPOS;
}

static bool ready(void) {
    conn = UINT32_MAX;
    if (!club_files_ready() || club_files_stored(CLUB_FILES_OWNER) == 0u) return false;
    return add_article(OF_STAFF, "staff") && add_article(OF_OWNERS, "owners") && add_article(ARCHIVED, "staff") &&
           change(ARCHIVED, "archive", "");
}

static uint32_t check_all(ctest_t *test) {
    uint32_t seen = 0;
    for (uint32_t place = 0; place < ARTICLES; place++) {
        for (uint32_t reader = 0; reader < READERS; reader++) {
            bool reads = reads_article(reader, place);
            CHECK_EQ_U64(test, club_files_whole(club_files_get((club_files_who)reader, files[place])), reads);
            if (reads) seen |= 1u << (place * READERS + reader);
        }
    }
    return seen;
}

static void t_a_file_is_seen_by_exactly_those_who_can_read_its_article(ctest_t *test) {
    evreplay_report report = {0};
    CHECK(test, ready());
    CHECK_EQ_U64(test, check_all(test), 0x1cfu);
    CHECK(test, change(OF_STAFF, "update", ",\"access\":\"owners\""));
    CHECK(test, change(OF_OWNERS, "update", ",\"access\":\"staff\""));
    CHECK_EQ_U64(test, check_all(test), 0x1f9u);
    CHECK(test, change(OF_OWNERS, "archive", ""));
    CHECK_EQ_U64(test, check_all(test), 0x1f9u);
    CHECK(test, club_files_tool("people", "\"action\":\"remove\",\"person\":2"));
    CHECK_EQ_U64(test, check_all(test), 0x169u);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static bool turns(uint32_t count) {
    for (uint32_t turn = 0; turn < count; turn++) {
        if (!club_files_turn()) return false;
    }
    return true;
}

static porter_client *slow_view(club_files_who who) {
    porter_client *client = club_files_get_begun(who, files[OF_STAFF]);
    if (client == NULL) return NULL;
    client->window = SLOW_BYTES;
    return turns(START_TURNS) ? client : NULL;
}

static void check_view(ctest_t *test, const porter_client *view, bool open) {
    CHECK(test, view != NULL);
    if (view == NULL) return;
    CHECK_EQ_U64(test, view->closed, !open);
    CHECK(test, !club_files_whole(view));
}

static void t_an_open_view_ends_soon_after_the_article_is_for_owners(ctest_t *test) {
    const porter_client *staff = NULL;
    const porter_client *owner = NULL;
    CHECK(test, ready());
    staff = slow_view(CLUB_FILES_STAFF);
    owner = slow_view(CLUB_FILES_OWNER);
    CHECK(test, change(OF_OWNERS, "update", ",\"body\":\"Another.\"") && turns(SOON_TURNS));
    check_view(test, staff, true);
    check_view(test, owner, true);
    CHECK(test, change(OF_STAFF, "update", ",\"access\":\"owners\"") && turns(SOON_TURNS));
    check_view(test, staff, false);
    check_view(test, owner, true);
}

static bool until_wall(int64_t seconds) {
    int64_t now_ms = (int64_t)(hostsim_now(&club_sim_host) - HOSTSIM_CLOCK_START_MS);
    int64_t left_ms = seconds * 1000 - now_ms;
    if (left_ms <= 0) return false;
    hostsim_advance(&club_sim_host, (uint64_t)left_ms);
    return turns(1);
}

static uint32_t ticks(void) {
    const cases_due_book *days = state_of("cases.due", sizeof *days);
    return days == NULL ? 0u : days->ticks;
}

static void check_before_the_tick(ctest_t *test) {
    CHECK(test, ready());
    CHECK(test, until_wall(WALL_TO_NOON_S + TICK_AFTER_S + 1) && club_files_settled());
    CHECK(test, until_wall(WALL_TO_NOON_S + HALF_DAY_S + TICK_AFTER_S - BEFORE_TICK_S));
}

static uint64_t night_records(ctest_t *test, bool viewing) {
    const porter_client *view = NULL;
    uint64_t before = 0;
    uint32_t ticked = 0;
    check_before_the_tick(test);
    if (viewing) view = slow_view(CLUB_FILES_STAFF);
    CHECK(test, turns(START_TURNS));
    before = evhost_next_seq(&club_sim_host.memory.host, CLUB_HOUSE);
    ticked = ticks();
    CHECK(test, turns(NIGHT_TURNS));
    CHECK_EQ_U64(test, ticks(), ticked + 1u);
    CHECK_EQ_U64(test, cases_media_permits_held(state_of("cases.desk", sizeof(cases_media_desk))), viewing);
    if (viewing) check_view(test, view, true);
    return evhost_next_seq(&club_sim_host.memory.host, CLUB_HOUSE) - before;
}

static void t_a_night_with_an_allowed_view_writes_no_more_than_one_without(ctest_t *test) {
    uint64_t idle = night_records(test, false);
    CHECK(test, idle > 0u);
    CHECK_EQ_U64(test, night_records(test, true), idle);
}

CTEST_SUITE("club_article_files",
            {"a_file_is_seen_by_exactly_those_who_can_read_its_article", t_a_file_is_seen_by_exactly_those_who_can_read_its_article},
            {"an_open_view_ends_soon_after_the_article_is_for_owners", t_an_open_view_ends_soon_after_the_article_is_for_owners},
            {"a_night_with_an_allowed_view_writes_no_more_than_one_without",
             t_a_night_with_an_allowed_view_writes_no_more_than_one_without})
