#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_reads_log.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/house/cases/cases_media/cases_media.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { EVENT_BYTES = 512, FILE_BYTES = 5, ARTICLES = 3, READERS = 4 };
enum { OF_STAFF = 0 };
enum { OWNER = 0, STAFF = 2 };

static const char *const emails[READERS] = {"caller01@example.org", "caller02@example.org", "caller03@example.org", "caller04@example.org"};
static const char *const gets[ARTICLES] = {"\"action\":\"get\",\"article\":<article-staff>", "\"action\":\"get\",\"article\":<article-owners>",
                                           "\"action\":\"get\",\"article\":<article-archived>"};
static _Alignas(8) unsigned char event[EVENT_BYTES];
static uint32_t files[ARTICLES];
static uint64_t conn;

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_HOUSE, name, &found);
    return found == bytes ? state : NULL;
}

static bool sent(uint16_t kind, uint32_t bytes) {
    evhost_input input = {.system = CLUB_HOUSE, .kind = kind, .len = bytes, .payload = event};
    if (evhost_push(&club_sim_host.memory.host, &input) != EVHOST_OK) return false;
    return hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool open_file(uint32_t article) {
    uint32_t length = strlen(emails[OWNER]) & UINT32_MAX;
    upload_article_asked asked = {.starts = evhost_starts(&club_sim_host.memory.host), .bytes = FILE_BYTES, .article = article,
                                  .email_bytes = length & UINT16_MAX, .kind = UPLOAD_KIND_IMAGE};
    conn++;
    asked.conn = conn;
    memcpy(event, &asked, sizeof asked);
    memcpy(event + sizeof asked, emails[OWNER], length);
    return sent(CASES_UPLOAD_ARTICLE_ASKED, sizeof asked + length);
}

static bool finish(uint32_t upload) {
    upload_finished finished = {.starts = evhost_starts(&club_sim_host.memory.host), .conn = conn, .bytes = FILE_BYTES, .upload = upload,
                                .outcome = UPLOAD_PUT_OK, .parts = 1, .type = UPLOAD_TYPE_JPEG};
    memcpy(event, &finished, sizeof finished);
    memset(event + sizeof finished, 'h', UPLOAD_HASH_BYTES);
    return sent(CASES_UPLOAD_FINISHED, sizeof finished + UPLOAD_HASH_BYTES);
}

static uint32_t stored(uint32_t article) {
    const cases_media_desk *desk = state_of("cases.desk", sizeof *desk);
    const cases_media_book *book = state_of("cases.media", sizeof *book);
    uint32_t upload = 0;
    if (desk == NULL || book == NULL || !open_file(article)) return 0;
    upload = desk->uploads[0].upload;
    if (upload == 0u || !finish(upload)) return 0;
    return cases_media_find(book, upload) == NULL ? 0u : upload;
}

static bool sees_file(uint32_t reader, uint32_t number) {
    const cases_media_desk *desk = state_of("cases.desk", sizeof *desk);
    uint32_t length = strlen(emails[reader]) & UINT32_MAX;
    upload_asked asked = {.starts = evhost_starts(&club_sim_host.memory.host), .number = number, .route = UPLOAD_ASK_GET,
                          .email_bytes = length & UINT16_MAX};
    conn++;
    asked.conn = conn;
    memcpy(event, &asked, sizeof asked);
    memcpy(event + sizeof asked, emails[reader], length);
    if (desk == NULL || !sent(CASES_UPLOAD_ASKED, sizeof asked + length)) return false;
    for (uint32_t index = 0; index < CASES_MEDIA_PERMITS; index++) {
        if (desk->permits[index].conn == conn && desk->permits[index].cut == 0u) return true;
    }
    return false;
}

static bool reads_article(uint32_t reader, uint32_t place) {
    core_str_t answer = club_reads_ask(reader, "knowhow", gets[place]);
    return answer.len > 0u && core_str_find(answer, core_str_from_cstr("\"isError\":true")) >= answer.len;
}

static bool ready(void) {
    const knowhow_book *book = NULL;
    conn = 0;
    if (!club_reads_log_made()) return false;
    book = state_of("knowhow.book", sizeof *book);
    if (book == NULL || book->count != ARTICLES) return false;
    for (uint32_t place = 0; place < ARTICLES; place++) {
        files[place] = stored(book->articles[place].article);
        if (files[place] == 0u) return false;
    }
    return true;
}

static uint32_t check_all(ctest_t *test) {
    uint32_t seen = 0;
    for (uint32_t place = 0; place < ARTICLES; place++) {
        for (uint32_t reader = 0; reader < READERS; reader++) {
            bool reads = reads_article(reader, place);
            CHECK_EQ_U64(test, sees_file(reader, files[place]), reads);
            if (reads) seen |= 1u << (place * READERS + reader);
        }
    }
    return seen;
}

static void t_a_file_is_seen_by_exactly_those_who_can_read_its_article(ctest_t *test) {
    evreplay_report report = {0};
    CHECK(test, ready());
    CHECK_EQ_U64(test, check_all(test), 0xf1fu);
    CHECK(test, club_reads_ask(OWNER, "knowhow", "\"action\":\"update\",\"article\":<article-staff>,\"access\":\"owners\"").len > 0u);
    CHECK(test, club_reads_ask(OWNER, "knowhow", "\"action\":\"update\",\"article\":<article-owners>,\"access\":\"staff\"").len > 0u);
    CHECK_EQ_U64(test, check_all(test), 0xff1u);
    CHECK(test, club_reads_ask(OWNER, "knowhow", "\"action\":\"archive\",\"article\":<article-staff>").len > 0u);
    CHECK_EQ_U64(test, sees_file(OWNER, files[OF_STAFF]), 1);
    CHECK_EQ_U64(test, sees_file(STAFF, files[OF_STAFF]), 0);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_I64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

CTEST_SUITE("club_article_files", {"a_file_is_seen_by_exactly_those_who_can_read_its_article",
                                   t_a_file_is_seen_by_exactly_those_who_can_read_its_article})
