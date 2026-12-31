#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/cases/cases_media/cases_media.h"

enum { HOUSE_NUMBER = CLUB_HOUSE + 1, TEXT_BYTES = 512, EVENT_BYTES = 512, FILE_BYTES = 5, PLACES = 2 };

static const char owner[] = "caller01@example.org";
static const char staff[] = "caller02@example.org";
static char text[TEXT_BYTES];
static _Alignas(8) unsigned char event[EVENT_BYTES];
static uint64_t conn;
static uint32_t case_id;

static bool write_owners(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(text, sizeof text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\nCLUB_OWNERS=%s\n",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr, owner);
    if (written <= 0 || (size_t)written >= sizeof text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){text, (size_t)written}, 0600) == PORTS_KFS_OK;
}

static bool settled(void) {
    return hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
}

static bool tool(const char *name, const char *arguments) {
    uint32_t client = club_sim_tool(name, arguments);
    core_str_t answer = client != 0u && settled() ? hostsim_answer_of(&club_sim_host, client) : (core_str_t){0};
    bool served = club_sim_served(answer);
    size_t length = answer.len < sizeof text ? answer.len : sizeof text - 1u;
    if (length > 0u) memcpy(text, answer.ptr + answer.len - length, length);
    text[length] = 0;
    club_sim_host.client_count = 0;
    return served;
}

static bool case_tool(const char *action, const char *rest) {
    static char arguments[TEXT_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"case\":%u%s", action, (unsigned)case_id, rest);
    return written > 0 && (size_t)written < sizeof arguments && tool("cases", arguments);
}

static bool erase(void) {
    static char rest[TEXT_BYTES];
    int written = snprintf(rest, sizeof rest, ",\"reason\":\"test\",\"confirm\":\"erase case %u\"", (unsigned)case_id);
    return written > 0 && (size_t)written < sizeof rest && case_tool("erase", rest);
}

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_HOUSE, name, &found);
    return found == bytes ? state : NULL;
}

static bool ready(void) {
    hostsim_config given = {.root = club_sim_root(0)};
    const cases_book *book;
    conn = 0;
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !write_owners()) return false;
    if (hostsim_serve_keys(&club_sim_host) != 1 || !club_sim_again()) return false;
    if (!tool("people", "\"action\":\"add\",\"name\":\"staff-a\",\"email\":\"caller02@example.org\"")) return false;
    if (!tool("cases", "\"action\":\"open\",\"title\":\"Fight at the door\",\"place\":\"outside\"")) return false;
    book = state_of("cases.book", sizeof *book);
    if (book == NULL || book->count != 1u) return false;
    case_id = book->cases[0].case_id;
    return case_tool("grant", ",\"person\":2,\"level\":\"view\"");
}

static evhost_rc push(uint16_t kind, uint32_t bytes) {
    evhost_input input = {.system = CLUB_HOUSE, .kind = kind, .len = bytes, .payload = event};
    return evhost_push(&club_sim_host.memory.host, &input);
}

static evhost_rc ask(uint8_t route, uint32_t number, const char *email) {
    uint32_t length = strlen(email) & UINT32_MAX;
    upload_asked asked = {.starts = evhost_starts(&club_sim_host.memory.host), .number = number, .route = route,
                          .email_bytes = length & UINT16_MAX};
    if (route == UPLOAD_ASK_OPEN) {
        asked.bytes = FILE_BYTES;
        asked.case_id = case_id;
        asked.kind = UPLOAD_KIND_IMAGE;
        asked.scope = UPLOAD_SCOPE_CASE;
    }
    conn++;
    asked.conn = conn;
    memcpy(event, &asked, sizeof asked);
    memcpy(event + sizeof asked, email, length);
    return push(CASES_UPLOAD_ASKED, sizeof asked + length);
}

static evhost_rc finish(uint32_t upload) {
    upload_finished finished = {.starts = evhost_starts(&club_sim_host.memory.host), .conn = conn, .bytes = FILE_BYTES, .upload = upload,
                                .outcome = UPLOAD_PUT_OK, .parts = 1, .type = UPLOAD_TYPE_JPEG};
    memcpy(event, &finished, sizeof finished);
    memset(event + sizeof finished, 'h', UPLOAD_HASH_BYTES);
    return push(CASES_UPLOAD_FINISHED, sizeof finished + UPLOAD_HASH_BYTES);
}

static evhost_rc sent(uint32_t media) {
    upload_sent record = {.starts = evhost_starts(&club_sim_host.memory.host), .conn = conn, .bytes = FILE_BYTES, .media = media,
                          .outcome = UPLOAD_SENT_CUT};
    memcpy(event, &record, sizeof record);
    return push(CASES_UPLOAD_SENT, sizeof record);
}

static uint32_t written(uint16_t kind) {
    return club_sim_walk(&club_sim_walked) ? walk_kit_kinds(&club_sim_walked, HOUSE_NUMBER, kind) : UINT32_MAX;
}

static uint32_t stored_file(void) {
    const cases_media_desk *desk = state_of("cases.desk", sizeof *desk);
    const cases_media_book *book = state_of("cases.media", sizeof *book);
    uint32_t upload = 0;
    if (desk == NULL || book == NULL || ask(UPLOAD_ASK_OPEN, 0, owner) != EVHOST_OK || !settled()) return 0;
    upload = desk->uploads[0].upload;
    if (upload == 0u || finish(upload) != EVHOST_OK || !settled() || book->count != 1u) return 0;
    return book->items[0].media;
}

static uint32_t fate(void) {
    static unsigned char hash[UPLOAD_HASH_BYTES];
    memset(hash, 'h', sizeof hash);
    return house_media_fate(&house_system, hash);
}

static void t_a_file_goes_from_the_upload_to_the_erase_and_replays(ctest_t *test) {
    evreplay_report report = {0};
    uint32_t media = 0;
    CHECK(test, ready());
    CHECK_EQ_U64(test, fate(), CASES_MEDIA_UNKNOWN);
    media = stored_file();
    CHECK(test, media != 0u);
    CHECK_EQ_U64(test, fate(), CASES_MEDIA_USED);
    CHECK_EQ_I64(test, ask(UPLOAD_ASK_GET, media, staff), EVHOST_OK);
    CHECK(test, settled());
    CHECK(test, case_tool("revoke", ",\"person\":2"));
    CHECK_EQ_I64(test, sent(media), EVHOST_OK);
    CHECK(test, settled());
    CHECK(test, erase());
    CHECK_EQ_U64(test, fate(), CASES_MEDIA_ERASED);
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_MEDIA_SET), 1);
    CHECK_EQ_U64(test, written(CASES_UPLOAD_SERVE), 1);
    CHECK_EQ_U64(test, written(CASES_RIGHTS_CHANGED), 1);
    CHECK_EQ_U64(test, written(CASES_UPLOAD_REVOKED), 1);
    CHECK_EQ_U64(test, written(CASES_UPLOAD_SENT), 1);
    CHECK_EQ_U64(test, written(CASES_UPLOAD_SWEEP), 1);
    CHECK_EQ_U64(test, written(EV_KIND_STEP_REFUSED), 0);
    CHECK_EQ_I64(test, hostsim_replay(&club_sim_host, &report), EVREPLAY_SAME);
}

static void t_ticks_and_calls_go_on_while_both_places_are_full(ctest_t *test) {
    CHECK(test, ready());
    for (uint32_t round = 0; round < 8u; round++) {
        for (uint32_t place = 0; place < PLACES; place++) CHECK_EQ_I64(test, ask(UPLOAD_ASK_GET, 1, owner), EVHOST_OK);
        hostsim_advance(&club_sim_host, 43200000u);
        CHECK(test, case_tool("get", ""));
        CHECK(test, strstr(text, "Files: none") != NULL);
    }
    CHECK(test, hostsim_running(&club_sim_host));
    CHECK(test, club_sim_stopped());
    CHECK_EQ_U64(test, written(CASES_UPLOAD_ASKED), 16);
    CHECK_EQ_U64(test, written(CASES_UPLOAD_ANSWER), 16);
    CHECK_EQ_U64(test, written(EV_KIND_STEP_REFUSED), 0);
}

CTEST_SUITE("club_media", {"a_file_goes_from_the_upload_to_the_erase_and_replays", t_a_file_goes_from_the_upload_to_the_erase_and_replays},
            {"ticks_and_calls_go_on_while_both_places_are_full", t_ticks_and_calls_go_on_while_both_places_are_full})
