#include "apps/club/app/tests/club_files.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_house.h"
#include "apps/club/app/tests/club_sim.h"
#include "lib/drv/media/tests/mediakit.h"
#include "systems/house/cases/cases_keep/cases_keep.h"
#include "systems/house/system/house_system.h"

enum { WORDS = 12, WORDS_OFF = 8, WORD_BYTES = 64, TEXT_BYTES = 512, TOKEN_BYTES = 2048, TURNS = 60, PEOPLE = 3, TURN_MS = 50,
       EXPORT_FILES = 8, EXPORT_DATA_BYTES = 4194304, EXPORT_ROOM_BYTES = 12582912 };

static const char OWNER[] = "caller01@example.org";
static const char PAGE[] = "<!doctype html><title>Files</title>";
static const char *const WORD_LIST[WORDS] = {"clubd", "serve", "--dir", "/srv/hostsim", "--port", "8080", "--credentials",
                                             "/etc/hostsim/credentials", "--media-port", "18090", "--media-origin",
                                             "https://media.example.com"};
static const char *const NAMES[PEOPLE] = {"caller01", "caller02", "caller03"};

static bool (*open_before)(void *context, uint8_t place, const char *path, ports_kfs_t *files);
static char word_bytes[WORDS][WORD_BYTES];
static char *words[WORDS];
static char tokens[PEOPLE][TOKEN_BYTES];
static unsigned char photo[CLUB_FILES_PHOTO_BYTES];
static char text[TEXT_BYTES];
static root_config config;
static plis_t listener;
static simfs_t export_fs;
static _Alignas(16) unsigned char export_room[EXPORT_ROOM_BYTES];
uint32_t club_files_case;

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    if (place != ROOT_PLACE_MEDIA && place != ROOT_PLACE_EXPORTS) return open_before(context, place, path, files);
    *files = place == ROOT_PLACE_MEDIA ? mediakit_files() : simfs_port(&export_fs);
    return true;
}

static bool write_owners(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    int written = snprintf(text, sizeof text,
                           "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\nACCESS_MODE=enforce\nCLUB_OWNERS=%s\n",
                           (int)issuer.len, issuer.ptr, (int)audience.len, audience.ptr, (int)reader.len, reader.ptr, OWNER);
    if (written <= 0 || (size_t)written >= sizeof text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), text, (size_t)written, 0600) == PORTS_KFS_OK;
}

static bool take_tokens(void) {
    for (uint32_t index = 0; index < PEOPLE; index++) {
        core_str_t token = hostsim_token(NAMES[index]);
        if (token.len == 0 || token.len >= TOKEN_BYTES) return false;
        memcpy(tokens[index], token.ptr, token.len);
        tokens[index][token.len] = 0;
    }
    return true;
}

static void give_words(void) {
    for (uint32_t index = 0; index < WORDS; index++) {
        memcpy(word_bytes[index], WORD_LIST[index], strlen(WORD_LIST[index]) + 1u);
        words[index] = word_bytes[index];
    }
    club_sim_host.words = (root_words){.count = WORDS, .words = words};
}

static void give_root(void) {
    config = *club_sim_root(0);
    config.media_page = (mserve_text){.bytes = mediakit_bytes(PAGE), .len = sizeof PAGE - 1u};
    config.media_script = config.media_page;
    config.media_fate = (mserve_fate){.context = NULL, .look = house_media_fate};
}

static bool give_world(void) {
    open_before = club_sim_host.world.open;
    club_sim_host.world.open = open_place;
    club_sim_host.world.media_listener = &listener;
    give_words();
    if (!simfs_init(&export_fs, export_room, sizeof export_room, EXPORT_FILES, EXPORT_DATA_BYTES)) return false;
    return write_owners() && mediakit_start(MEDIA_PART_BYTES_MAX, 0);
}

static void drop_reserve(void) {
    root_media *media = &club_sim_host.memory.media;
    media->stored.config.reserve_bytes = 0;
    media->kept_exports.config.reserve_bytes = 0;
}

bool club_files_again(void) {
    porter_net_reset();
    if (!plis_init(&listener, porter_net(), NULL) || !club_sim_again()) return false;
    drop_reserve();
    return club_sim_host.memory.media.listening;
}

bool club_files_switched_off(void) {
    porter_net_reset();
    club_sim_host.words.count = WORDS_OFF;
    return plis_init(&listener, porter_net(), NULL) && club_sim_again() && !club_sim_host.memory.media.listening;
}

bool club_files_switched_on(void) {
    club_sim_host.words.count = WORDS;
    return club_files_again();
}

bool club_files_turn(void) {
    hostsim_advance(&club_sim_host, TURN_MS);
    return hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING;
}

bool club_files_settled(void) {
    for (uint32_t turn = 0; turn < TURNS; turn++) {
        if (!club_files_turn()) return false;
    }
    return true;
}

bool club_files_tool(const char *name, const char *arguments) {
    uint32_t client = club_sim_tool(name, arguments);
    bool ran = client != 0u && hostsim_turn(&club_sim_host) == HOSTSIM_RUNNING && hostsim_settle(&club_sim_host) == HOSTSIM_RUNNING;
    core_str_t answer = ran ? hostsim_answer_of(&club_sim_host, client) : (core_str_t){0};
    size_t length = answer.len < sizeof text ? answer.len : sizeof text - 1u;
    if (length > 0u) memcpy(text, answer.ptr + answer.len - length, length);
    text[length] = 0;
    club_sim_host.client_count = 0;
    return length > 0u && strstr(text, "\"isError\":true") == NULL;
}

bool club_files_case_tool(const char *action, const char *rest) {
    static char arguments[TEXT_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"case\":%u%s", action, (unsigned)club_files_case, rest);
    return written > 0 && (size_t)written < sizeof arguments && club_files_tool("cases", arguments);
}

bool club_files_erase(void) {
    static char rest[TEXT_BYTES];
    int written = snprintf(rest, sizeof rest, ",\"reason\":\"test\",\"confirm\":\"erase case %u\"", (unsigned)club_files_case);
    return written > 0 && (size_t)written < sizeof rest && club_files_case_tool("erase", rest);
}

static const void *state_of(const char *name, uint32_t bytes) {
    uint32_t found = 0;
    const void *state = hostsim_state(&club_sim_host, CLUB_HOUSE, name, &found);
    return found == bytes ? state : NULL;
}

uint32_t club_files_exports_kept(void) {
    static ports_kfs_dirent_t found[EXPORT_FILES];
    ports_kfs_t files = simfs_port(&export_fs);
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){.ptr = "", .len = 0}, found, EXPORT_FILES, &count, &more) != PORTS_KFS_OK) return UINT32_MAX;
    return more ? UINT32_MAX : count;
}

const cases_media_book *club_files_book(void) {
    return state_of("cases.media", sizeof(cases_media_book));
}

static bool fill_club(void) {
    const cases_book *book;
    if (!club_files_tool("people", "\"action\":\"add\",\"name\":\"staff-a\",\"email\":\"caller02@example.org\"")) return false;
    if (!club_files_tool("cases", "\"action\":\"open\",\"title\":\"Fight at the door\",\"place\":\"outside\"")) return false;
    book = state_of("cases.book", sizeof *book);
    if (book == NULL || book->count != 1u) return false;
    club_files_case = book->cases[0].case_id;
    return club_files_case_tool("grant", ",\"person\":2,\"level\":\"view\"");
}

bool club_files_ready(void) {
    static const unsigned char start[] = {0xFF, 0xD8, 0xFF, 0xE0};
    hostsim_config given = {0};
    give_root();
    given.root = &config;
    mediakit_fill(photo, sizeof photo, 1);
    memcpy(photo, start, sizeof start);
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || !give_world() || !take_tokens()) return false;
    return hostsim_serve_keys(&club_sim_host) == 1 && club_files_again() && fill_club();
}

static porter_client *ask(club_files_who who, mediakit_head spec) {
    spec.token = tokens[who];
    return porter_ask(&spec);
}

static porter_client *settled(porter_client *client) {
    return client != NULL && club_files_settled() ? client : NULL;
}

static const char *target_of(uint32_t number, const char *rest) {
    static char target[TEXT_BYTES];
    int written = snprintf(target, sizeof target, "/media/%u%s", (unsigned)number, rest);
    return written > 0 && (size_t)written < sizeof target ? target : "";
}

static porter_client *post_begun(club_files_who who, const char *target, const char *body) {
    static char length[WORD_BYTES];
    porter_client *client;
    int written = snprintf(length, sizeof length, "%zu", strlen(body));
    if (written <= 0) return NULL;
    client = ask(who, mediakit_post(target, length));
    if (client == NULL) return NULL;
    client->more = mediakit_bytes(body);
    client->more_len = strlen(body);
    return client;
}

static porter_client *post(club_files_who who, const char *target, const char *body) {
    return settled(post_begun(who, target, body));
}

porter_client *club_files_get_begun(club_files_who who, uint32_t number) {
    return ask(who, mediakit_get(target_of(number, "")));
}

porter_client *club_files_get(club_files_who who, uint32_t number) {
    return settled(club_files_get_begun(who, number));
}

porter_client *club_files_export(club_files_who who, uint32_t case_id) {
    static char target[WORD_BYTES];
    int written = snprintf(target, sizeof target, "/media/export/%u", (unsigned)case_id);
    return written > 0 ? settled(ask(who, mediakit_get(target))) : NULL;
}

porter_client *club_files_open(club_files_who who, uint32_t case_id) {
    static char body[TEXT_BYTES];
    int written = snprintf(body, sizeof body, "{\"kind\":\"image\",\"bytes\":%u,\"scope\":\"case\",\"case\":%u}",
                           (unsigned)sizeof photo, (unsigned)case_id);
    return written > 0 ? post(who, "/media/open", body) : NULL;
}

porter_client *club_files_part(club_files_who who, uint32_t upload) {
    porter_client *client = ask(who, mediakit_put(target_of(upload, "/0"), "5000"));
    if (client == NULL) return NULL;
    client->more = photo;
    client->more_len = sizeof photo;
    return settled(client);
}

porter_client *club_files_done(club_files_who who, uint32_t upload) {
    return post(who, target_of(upload, "/done"), "{}");
}

porter_client *club_files_done_begun(club_files_who who, uint32_t upload) {
    return post_begun(who, target_of(upload, "/done"), "{}");
}

uint32_t club_files_stored(club_files_who who) {
    uint32_t upload = porter_number(club_files_open(who, club_files_case), "\"upload\":");
    if (upload == 0u || porter_status(club_files_part(who, upload)) != MEDIA_STATUS_OK) return 0;
    return porter_number(club_files_done(who, upload), "\"media\":");
}

bool club_files_whole(const porter_client *client) {
    const unsigned char *body = NULL;
    if (porter_status(client) != MEDIA_STATUS_OK) return false;
    return porter_body(client, &body) == sizeof photo && memcmp(body, photo, sizeof photo) == 0;
}
