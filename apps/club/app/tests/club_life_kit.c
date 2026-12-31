#include "apps/club/app/tests/club_life_kit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "lib/base/core/narrow.h"
#include "lib/sim/testfit/testfit.h"

enum {
    LIFE_TEXT_BYTES = 2048,
    LIFE_REPLY_BYTES = 16384,
    LIFE_YES_BYTES = 256,
    LIFE_CODE_CHARS = 16,
    LIFE_LIST_PAGES = 16,
    LIFE_BLOBS_STORE = 201326592,
    LIFE_BLOBS_ROOM = 16777216,
    LIFE_DISK_BYTES = 67108864,
    LIFE_PAGES = 64,
    LIFE_LIST_BYTES = 64,
    LIFE_FIRST_MESSAGE = 42,
    LIFE_ANSWER_BYTES = 256,
    LIFE_CHAT_CHARS = 32
};

typedef struct life_answer {
    const char *body;
    https_outcome outcome;
    uint16_t status;
} life_answer;

static const char life_key[] = "TELEGRAM_BOT_TOKEN=1000001:fake-test-token\nTELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\n";
static const char life_calendar[] =
    "D1_BRAND_1=5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club\n"
    "D1_ACCOUNT=acct01\nD1_ACCOUNT_HOSTS=api.cloudflare.com\n"
    "D1_DATABASE=db01\nD1_DATABASE_HOSTS=api.cloudflare.com\n"
    "D1_TOKEN=fake-d1-token-001\nD1_TOKEN_HOSTS=api.cloudflare.com\n";
static const char life_pictures[] = "D1_IMAGE_BASE=https://media.club.example/events/\n";
static const char life_new_pictures[] = "D1_IMAGE_BASE=https://other.club.example/events/\n";

static const char *life_caller = "caller01";
static const life_answer life_answers[] = {
    [CLUB_LIFE_SIDE_WELL] = {"", HTTPS_ANSWERED, 200},
    [CLUB_LIFE_SIDE_401] = {"{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}", HTTPS_ANSWERED, 401},
    [CLUB_LIFE_SIDE_403] = {"{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: bot was kicked\"}", HTTPS_ANSWERED, 403},
    [CLUB_LIFE_SIDE_503] = {"{\"ok\":false,\"error_code\":503,\"description\":\"Service Unavailable\"}", HTTPS_ANSWERED, 503},
    [CLUB_LIFE_SIDE_LOST] = {"", HTTPS_TIMEOUT, 0},
    [CLUB_LIFE_SIDE_429] = {"{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\"}", HTTPS_ANSWERED, 429},
    [CLUB_LIFE_SIDE_429_WAIT] = {"{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 900\","
                                 "\"parameters\":{\"retry_after\":900}}", HTTPS_ANSWERED, 429},
    [CLUB_LIFE_SIDE_503_SENT] = {"{\"ok\":false,\"error_code\":503,\"description\":\"Service Unavailable\"}", HTTPS_ANSWERED, 503},
    [CLUB_LIFE_SIDE_LOST_BEFORE] = {"", HTTPS_TIMEOUT, 0},
    [CLUB_LIFE_SIDE_CUT] = {"{\"ok\":true,\"result\":{\"mess", HTTPS_ANSWERED, 200},
    [CLUB_LIFE_SIDE_TOO_LARGE] = {"", HTTPS_TOO_LARGE, 0},
    [CLUB_LIFE_SIDE_413] = {"{\"ok\":false,\"error_code\":413,\"description\":\"Request Entity Too Large\"}", HTTPS_ANSWERED, 413},
    [CLUB_LIFE_SIDE_NO_CHAT] = {"{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: chat not found\"}",
                                HTTPS_ANSWERED, 400},
    [CLUB_LIFE_SIDE_NO_RIGHTS] = {"{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: need administrator rights"
                                  " in the channel chat\"}", HTTPS_ANSWERED, 400},
    [CLUB_LIFE_SIDE_NO_SUCH_BOT] = {"{\"ok\":false,\"error_code\":404,\"description\":\"Not Found\"}", HTTPS_ANSWERED, 404},
    [CLUB_LIFE_SIDE_BAD_TEXT] = {"{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message text is empty\"}",
                                 HTTPS_ANSWERED, 400},
};
static const life_answer life_updates = {"{\"ok\":true,\"result\":[]}", HTTPS_ANSWERED, 200};
static const life_answer life_deleted = {"{\"ok\":true,\"result\":true}", HTTPS_ANSWERED, 200};
static const life_answer life_none_to_delete = {
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to delete not found\"}", HTTPS_ANSWERED, 400};
static const life_answer life_no_delete = {"{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message can't be deleted\"}",
                                          HTTPS_ANSWERED, 400};
static const life_answer life_none_to_edit = {
    "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: message to edit not found\"}", HTTPS_ANSWERED, 400};

club_life_far club_life_telegram;
static char life_text[LIFE_TEXT_BYTES];
static char life_reply[LIFE_REPLY_BYTES];
static char life_yes[LIFE_YES_BYTES];
static _Alignas(16) unsigned char life_blobs[LIFE_BLOBS_STORE];

static https_outcome life_give(const https_exchange *call, https_reply *reply, const life_answer *answer) {
    size_t length = strlen(answer->body);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    if (length > 0u) memcpy(call->answer, answer->body, length);
    reply->exchanged = answer == &life_answers[CLUB_LIFE_SIDE_LOST_BEFORE] ? 0u : 1u;
    reply->status = answer->status;
    reply->body_len = length;
    return answer->outcome;
}

static void life_keep(char *place, size_t room, core_str_t text) {
    size_t length = text.len < room - 1u ? text.len : room - 1u;
    if (length > 0u) memcpy(place, text.ptr, length);
    place[length] = '\0';
}

static const char *life_chat(const https_exchange *call) {
    static const char before[] = "\"chat_id\":\"";
    static char chat[LIFE_CHAT_CHARS];
    size_t place = core_str_find(call->wire->body, core_str_from_cstr(before));
    size_t length = 0;
    if (place == CORE_NPOS) return "-1009998887776";
    for (place += strlen(before); place < call->wire->body.len && call->wire->body.ptr[place] != '"'; place++) {
        if (length < sizeof chat - 1u) {
            chat[length] = call->wire->body.ptr[place];
            length++;
        }
    }
    chat[length] = '\0';
    return chat;
}

static https_outcome life_give_message(const https_exchange *call, https_reply *reply, uint32_t index) {
    static char body[LIFE_ANSWER_BYTES];
    life_answer answer = {body, HTTPS_ANSWERED, 200};
    (void)snprintf(body, sizeof body, "{\"ok\":true,\"result\":{\"message_id\":%u,\"chat\":{\"id\":%s,\"type\":\"channel\"}}}",
                   (unsigned)index + LIFE_FIRST_MESSAGE, life_chat(call));
    return life_give(call, reply, &answer);
}

static bool life_is_sent(club_life_side side) {
    return side == CLUB_LIFE_SIDE_WELL || side == CLUB_LIFE_SIDE_LOST || side == CLUB_LIFE_SIDE_503_SENT || side == CLUB_LIFE_SIDE_CUT ||
           side == CLUB_LIFE_SIDE_TOO_LARGE;
}

static https_outcome life_send(club_life_far *far, const https_exchange *call, https_reply *reply) {
    uint32_t index = far->sends;
    if (index < CLUB_LIFE_ASKED) {
        club_life_asked *asked = &far->asked[index];
        asked->wall_ms = hostsim_wall_ms(&club_sim_host);
        asked->true_ms = club_life_true_ms();
        asked->answer = far->side;
        asked->online = life_is_sent(far->side);
        life_keep(asked->body, sizeof asked->body, call->wire->body);
    }
    far->sends++;
    if (far->side == CLUB_LIFE_SIDE_WELL) return life_give_message(call, reply, index);
    return life_give(call, reply, &life_answers[far->side]);
}

uint32_t club_life_telegram_online(const char *words) {
    uint32_t online = 0;
    for (uint32_t index = 0; index < club_life_telegram.sends && index < CLUB_LIFE_ASKED; index++) {
        const club_life_asked *asked = &club_life_telegram.asked[index];
        if (asked->online && strstr(asked->body, words) != NULL) online++;
    }
    return online;
}

uint32_t club_life_telegram_number(const char *words) {
    for (uint32_t index = 0; index < club_life_telegram.sends && index < CLUB_LIFE_ASKED; index++) {
        const club_life_asked *asked = &club_life_telegram.asked[index];
        if (asked->online && strstr(asked->body, words) != NULL) return index + LIFE_FIRST_MESSAGE;
    }
    return 0;
}

void club_life_telegram_by_hand(const char *words) {
    uint32_t number = club_life_telegram_number(words);
    if (number != 0u) club_life_telegram.asked[number - LIFE_FIRST_MESSAGE].online = false;
}

static club_life_asked *life_message(club_life_far *far, uint32_t *index) {
    const char *place = strstr(far->body, "\"message_id\":");
    unsigned number = 0;
    if (place == NULL || sscanf(place, "\"message_id\":%u", &number) != 1) return NULL;
    if (number < LIFE_FIRST_MESSAGE || number - LIFE_FIRST_MESSAGE >= CLUB_LIFE_ASKED) return NULL;
    *index = number - LIFE_FIRST_MESSAGE;
    return far->asked[*index].online ? &far->asked[*index] : NULL;
}

static void life_change_done(const club_life_far *far, const https_exchange *call, club_life_asked *asked, bool deletes) {
    if (asked == NULL || !life_is_sent(far->side)) return;
    if (deletes) asked->online = false;
    else life_keep(asked->body, sizeof asked->body, call->wire->body);
}

static https_outcome life_change(club_life_far *far, const https_exchange *call, https_reply *reply, bool deletes) {
    uint32_t index = 0;
    club_life_asked *asked = life_message(far, &index);
    if (deletes) far->deletes++;
    else far->edits++;
    if (deletes && far->refuse_deletes) return life_give(call, reply, &life_no_delete);
    life_change_done(far, call, asked, deletes);
    if (far->side != CLUB_LIFE_SIDE_WELL) return life_give(call, reply, &life_answers[far->side]);
    if (asked == NULL) return life_give(call, reply, deletes ? &life_none_to_delete : &life_none_to_edit);
    return deletes ? life_give(call, reply, &life_deleted) : life_give_message(call, reply, index);
}

static bool life_path_has(const https_exchange *call, const char *part) {
    return core_str_find(call->wire->path, core_str_from_cstr(part)) != CORE_NPOS;
}

static https_outcome life_telegram(club_life_far *far, const https_exchange *call, https_reply *reply) {
    if (life_path_has(call, "/getUpdates")) {
        far->polls++;
        return life_give(call, reply, &life_updates);
    }
    life_keep(far->body, sizeof far->body, call->wire->body);
    if (life_path_has(call, "/sendMessage") || life_path_has(call, "/sendPhoto")) return life_send(far, call, reply);
    if (life_path_has(call, "/deleteMessage")) return life_change(far, call, reply, true);
    if (life_path_has(call, "/editMessage")) return life_change(far, call, reply, false);
    far->others++;
    return HTTPS_UNREACHABLE;
}

static https_outcome life_serve_host(club_life_far *far, const https_exchange *call, https_reply *reply) {
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.cloudflare.com"))) return club_order_world_answer(call, reply);
    if (club_life_google_serves(call)) return club_life_google_answer(call, reply);
    if (club_life_facebook_serves(call)) return club_life_facebook_answer(call, reply);
    if (club_life_hands_serves(call)) return club_life_hands_answer(call, reply);
    if (core_str_eq(call->wire->host, core_str_from_cstr("api.telegram.org"))) return life_telegram(far, call, reply);
    return HTTPS_UNREACHABLE;
}

static https_outcome life_serve(void *context, const https_exchange *call, https_reply *reply) {
    club_life_change_answer answer;
    https_outcome outcome;
    if (call == NULL || call->wire == NULL || reply == NULL) return HTTPS_UNREACHABLE;
    if (club_life_hands_key_is_refused(call)) return club_life_hands_refuse_key(call, reply);
    if (club_life_hands_refuses(call)) return club_life_hands_refuse(call, reply);
    answer = club_life_change_take(call);
    if (answer == CLUB_LIFE_CHANGE_REFUSED) return club_life_change_refuse(call, reply);
    if (answer == CLUB_LIFE_CHANGE_SILENT) return club_life_change_lose(reply);
    outcome = life_serve_host(context, call, reply);
    return answer == CLUB_LIFE_CHANGE_LOST ? club_life_change_lose(reply) : outcome;
}

static const char *life_picture_line(uint32_t has) {
    if ((has & CLUB_LIFE_HAS_NEW_PICTURES) != 0u) return life_new_pictures;
    return (has & CLUB_LIFE_HAS_PICTURES) != 0u ? life_pictures : "";
}

static const char *life_line(uint32_t has, uint32_t flag, const char *line) {
    return (has & flag) != 0u ? line : "";
}

static bool life_credentials(uint32_t has) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t issuer = hostsim_setting("issuer");
    core_str_t audience = hostsim_setting("audience");
    core_str_t reader = hostsim_setting("reader_client_id");
    uint16_t bytes[3];
    int written;
    if (!core_narrow_u16(issuer.len, &bytes[0]) || !core_narrow_u16(audience.len, &bytes[1])) return false;
    if (!core_narrow_u16(reader.len, &bytes[2])) return false;
    written = snprintf(life_text, sizeof life_text,
                       "ACCESS_ISSUER=%.*s\nACCESS_AUDIENCE=%.*s\nACCESS_READER_CLIENT_ID=%.*s\n"
                       "ACCESS_MODE=enforce\nCLUB_OWNERS=caller01@example.org\n%s%s%s%s%s%s",
                       bytes[0], issuer.ptr, bytes[1], audience.ptr, bytes[2], reader.ptr,
                       life_line(has, CLUB_LIFE_HAS_CALENDAR, life_calendar), life_picture_line(has),
                       life_line(has, CLUB_LIFE_HAS_GOOGLE, club_life_google_keys),
                       life_line(has, CLUB_LIFE_HAS_FACEBOOK, club_life_facebook_keys),
                       life_line(has, CLUB_LIFE_HAS_HANDS, club_life_hands_keys), life_line(has, CLUB_LIFE_HAS_KEY, life_key));
    if (written <= 0 || (size_t)written >= sizeof life_text) return false;
    return files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){life_text, (size_t)written}, 0600) == PORTS_KFS_OK;
}

static int64_t life_wall_start_s = HOSTSIM_WALL_START;

static bool life_put_log(const hostsim_config *given, const club_life_log *log) {
    if (log->count == 0) return true;
    return given->data.ops->append_sync(given->data.ctx, core_str_from_cstr("events.raw"), log->bytes, log->count) == PORTS_KFS_OK;
}

static const hostsim_serve_ops life_serve_ops = {.serve = life_serve};

bool club_life_start_on(const club_life_log *log, uint32_t has) {
    const root_config *root = club_sim_root(0);
    hostsim_config given = {.root = root, .wall_start = log->wall_s, .serve = &life_serve_ops, .serve_context = &club_life_telegram,
                            .blobs = {life_blobs, sizeof life_blobs, hostsim_push_mark(root) + LIFE_BLOBS_ROOM}};
    life_wall_start_s = log->wall_s != 0 ? log->wall_s : HOSTSIM_WALL_START;
    memset(&club_life_telegram, 0, sizeof club_life_telegram);
    memset(&club_life_google, 0, sizeof club_life_google);
    memset(&club_life_facebook, 0, sizeof club_life_facebook);
    memset(&club_life_change, 0, sizeof club_life_change);
    memset(&club_life_hands, 0, sizeof club_life_hands);
    if (!club_disk_ready_for(&given, LIFE_DISK_BYTES) || !life_put_log(&given, log)) return false;
    if (!hostsim_init(&club_sim_host, &given)) return false;
    return life_credentials(has) && hostsim_serve_keys(&club_sim_host) == 1u && club_sim_again();
}

bool club_life_start(uint32_t has) {
    club_life_log none = {0};
    club_order_world_clear();
    return club_life_start_on(&none, has);
}

bool club_life_restart(uint32_t has) {
    return club_sim_stopped() && life_credentials(has) && club_sim_again();
}

bool club_life_pass(uint64_t seconds) {
    return hostsim_run_for(&club_sim_host, seconds * 1000u) == HOSTSIM_RUNNING;
}

int64_t club_life_wall(void) {
    return hostsim_wall_ms(&club_sim_host) / 1000;
}

int64_t club_life_true_ms(void) {
    return life_wall_start_s * 1000 + (int64_t)(hostsim_now(&club_sim_host) - HOSTSIM_CLOCK_START_MS);
}

const char *club_life_reply(void) {
    return life_reply;
}

void club_life_be(const char *caller) {
    life_caller = caller;
}

bool club_life_call_once(const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token(life_caller)};
    uint32_t client;
    int written = snprintf(life_text, sizeof life_text,
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"%s\",\"arguments\":{%s}}}",
                           tool, arguments);
    life_reply[0] = '\0';
    if (written <= 0 || (size_t)written >= sizeof life_text) return false;
    request.body = (core_str_t){life_text, (size_t)written};
    club_sim_host.client_count = 0;
    client = hostsim_post(&club_sim_host, hostsim_now(&club_sim_host), &request);
    if (client == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    life_keep(life_reply, sizeof life_reply, hostsim_body_of(&club_sim_host, client));
    return life_reply[0] != '\0' && strstr(life_reply, "\"isError\":true") == NULL;
}

static void life_turn_to_the_last_page(const char *arguments) {
    static char next[LIFE_YES_BYTES];
    const char *from = strstr(life_reply, "again with from=");
    for (uint32_t page = 0; page < LIFE_LIST_PAGES && from != NULL; page++) {
        (void)snprintf(next, sizeof next, "%s,\"from\":%lu", arguments, strtoul(from + strlen("again with from="), NULL, 10));
        testfit_sure(club_life_call_once("posting", next) || life_reply[0] != '\0');
        from = strstr(life_reply, "again with from=");
    }
}

static bool life_was_shown_a_list(const char *arguments) {
    static const char hex[] = "0123456789abcdef";
    const char *code;
    int written;
    if (strstr(arguments, "\"switch_set\"") == NULL) return false;
    life_turn_to_the_last_page(arguments);
    code = strstr(life_reply, "leaves=");
    if (code == NULL) return false;
    code += strcspn(code, "\"") + 1u;
    if (strspn(code, hex) != LIFE_CODE_CHARS) return false;
    written = snprintf(life_yes, sizeof life_yes, "%s,\"leaves\":\"%.*s\"", arguments, LIFE_CODE_CHARS, code);
    return written > 0 && (size_t)written < sizeof life_yes;
}

bool club_life_call(const char *tool, const char *arguments) {
    if (club_life_call_once(tool, arguments)) return true;
    return life_was_shown_a_list(arguments) && club_life_call_once(tool, life_yes);
}

bool club_life_told(const char *arguments, const char *words) {
    return club_life_call("posting", arguments) && strstr(life_reply, words) != NULL;
}

static uint32_t life_times(const char *words) {
    uint32_t count = 0;
    for (const char *place = strstr(life_reply, words); place != NULL; place = strstr(place + 1, words)) {
        count++;
    }
    return count;
}

static bool life_page(const char *list, uint32_t offset) {
    char arguments[LIFE_LIST_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"%s\",\"offset\":%u", list, (unsigned)offset);
    return club_life_call("posting", arguments);
}

bool club_life_list_count(const char *list, const char *words, uint32_t *count) {
    unsigned offset = 0;
    *count = 0;
    for (uint32_t page = 0; page < LIFE_PAGES; page++) {
        const char *more;
        if (!life_page(list, offset)) return false;
        *count += life_times(words);
        more = strstr(life_reply, "\\u000amore=");
        if (more == NULL) return true;
        if (sscanf(more, "\\u000amore=%*u offset=%u", &offset) != 1) return false;
    }
    return false;
}
