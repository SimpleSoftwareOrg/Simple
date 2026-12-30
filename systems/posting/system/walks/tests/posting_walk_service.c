#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "rt/require.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { SERVICE_LIST = 6000, SERVICE_BODY = 256, SERVICE_ROW = 700, SERVICE_HOUR_S = 3600, SERVICE_DAY_S = 86400,
       SERVICE_MIDNIGHT_UTC = POSTING_BENCH_START_UTC - 8 * SERVICE_HOUR_S, SERVICE_FIRST_DAY = 15 };

static const char *const SERVICE_NUMBERS[] = {"\"message_id\":", "live", "100000000001_", "100000000000001_1000000000000000"};
static const char *const SERVICE_PREFIXES[] = {"", "live", "100000000001_", "100000000000001_1000000000000000"};

static size_t service_place(void) {
    if (walk_now()->channel == WALK_GOOGLE) return 1;
    if (walk_now()->channel != WALK_FACEBOOK) return 0;
    return walk_now()->has_long_number != 0 ? 3 : 2;
}

static const char *service_find(const char *bytes, size_t length, const char *needle) {
    const size_t size = strlen(needle);
    for (size_t place = 0; place + size <= length; place++) {
        if (memcmp(bytes + place, needle, size) == 0) return bytes + place + size;
    }
    return NULL;
}

static uint32_t service_digits(const char *bytes, size_t length, const char *label) {
    char digits[16];
    const char *found = service_find(bytes, length, label);
    size_t room = found == NULL ? 0 : length - (size_t)(found - bytes);
    if (room == 0) return 0;
    if (room >= sizeof digits) room = sizeof digits - 1u;
    memcpy(digits, found, room);
    digits[room] = '\0';
    return posting_kit_u32(strtoul(digits, NULL, 10));
}

static void service_event(char said[WALK_SAID], const char *bytes, size_t length) {
    const char *found = service_find(bytes, length, "\"event\":");
    size_t size = 0;
    int depth = 0;
    if (found == NULL) return;
    for (const size_t room = length - (size_t)(found - bytes); size < room && size + 1u < WALK_SAID; size++) {
        said[size] = found[size];
        if (found[size] == '{') depth++;
        if (found[size] != '}') continue;
        depth--;
        if (depth == 0) break;
    }
    said[size + 1u < WALK_SAID ? size + 1u : size] = '\0';
}

static int service_hex(char digit) {
    const unsigned char code = (unsigned char)digit;
    if (code >= '0' && code <= '9') return code - '0';
    return code >= 'a' ? code - 'a' + 10 : code - 'A' + 10;
}

static char service_byte(const char *digits) {
    const uint8_t byte = posting_kit_u8((uint64_t)(service_hex(digits[0]) * 16 + service_hex(digits[1])));
    char letter = 0;
    memcpy(&letter, &byte, sizeof letter);
    return letter;
}

static size_t service_letter(char said[2], char letter) {
    if (letter != '\n' && letter != '"' && letter != '\\') {
        said[0] = letter;
        return 1;
    }
    said[0] = '\\';
    said[1] = letter;
    if (letter == '\n') said[1] = 'n';
    return 2;
}

static void service_message(char said[WALK_SAID], const char *bytes, size_t length) {
    const char *found = service_find(bytes, length, "message=");
    const char *end = bytes + length;
    size_t size = 0;
    while (found != NULL && found < end && size + 3u < WALK_SAID) {
        char letter = *found;
        found++;
        if (letter == '&' || (unsigned char)letter < ' ') break;
        if (letter == '+') letter = ' ';
        if (letter == '%' && end - found >= 2) {
            letter = service_byte(found);
            found += 2;
        }
        size += service_letter(&said[size], letter);
    }
    said[size] = '\0';
}

static uint8_t service_method(void) {
    const uint8_t operation = walk_now()->operation;
    if (operation == CHANNELS_OP_SEND) return WALK_SEND;
    if (operation == CHANNELS_OP_EDIT) return WALK_EDIT;
    if (operation == CHANNELS_OP_DELETE) return WALK_DELETE;
    return operation == CHANNELS_OP_CHECK ? WALK_LOOK : WALK_NO_CALL;
}

static uint32_t service_text_number(const char *bytes, size_t length) {
    static const char *const PLAIN[] = {"Text number ", "Ok "};
    static const char *const FACEBOOK[] = {"Text+number+", "Text%20number%20", "Ok+", "Ok%20"};
    const bool is_facebook = walk_now()->channel == WALK_FACEBOOK;
    const char *const *labels = is_facebook ? FACEBOOK : PLAIN;
    const size_t total = is_facebook ? sizeof FACEBOOK / sizeof FACEBOOK[0] : sizeof PLAIN / sizeof PLAIN[0];
    for (size_t index = 0; index < total; index++) {
        const uint32_t found = service_digits(bytes, length, labels[index]);
        if (found != 0u) return found;
    }
    return 0u;
}

void walk_read_call(walk_call *call, const char *bytes, size_t length) {
    outcall_request head;
    if (length < sizeof head) return;
    memcpy(&head, bytes, sizeof head);
    call->go_seq = head.go_seq;
    call->method = service_method();
    call->number = service_digits(bytes, length, SERVICE_NUMBERS[service_place()]);
    call->text = service_text_number(bytes, length);
    call->is_photo = service_find(bytes, length, "/photos") != NULL ? 1 : 0;
    if (walk_now()->channel == WALK_GOOGLE) service_event(call->said, bytes, length);
    if (walk_now()->channel == WALK_FACEBOOK) service_message(call->said, bytes, length);
}

void walk_name_message(char *name, size_t size, uint32_t number) {
    (void)snprintf(name, size, "%s%u", SERVICE_PREFIXES[service_place()], (unsigned)number);
}

uint32_t walk_number_of(const char *name) {
    const char *prefix = SERVICE_PREFIXES[service_place()];
    const size_t size = strlen(prefix);
    return posting_kit_u32(strtoul(strncmp(name, prefix, size) == 0 ? name + size : name, NULL, 10));
}

static void service_google_body(char *body, size_t size, const walk_reply *reply) {
    if (reply->is_gone) (void)snprintf(body, size, "{\"error\":{\"code\":404,\"message\":\"Requested entity was not found.\",\"status\":\"NOT_FOUND\"}}");
    else if (reply->is_refused) (void)snprintf(body, size, "{\"error\":{\"code\":400,\"message\":\"refused\",\"status\":\"INVALID_ARGUMENT\"}}");
    else if (reply->method == WALK_DELETE) (void)snprintf(body, size, "{}");
    else (void)snprintf(body, size, "{\"name\":\"accounts/100001/locations/200002/localPosts/live%u\",\"state\":\"LIVE\"}", (unsigned)reply->number);
}

static void service_facebook_body(char *body, size_t size, const walk_reply *reply) {
    static const char gone[] = "{\"error\":{\"message\":\"Object does not exist\",\"type\":\"GraphMethodException\",\"code\":100,\"error_subcode\":33}}";
    if (reply->is_gone) (void)snprintf(body, size, "%s", gone);
    else if (reply->is_refused) (void)snprintf(body, size, "{\"error\":{\"message\":\"refused\",\"type\":\"OAuthException\",\"code\":100}}");
    else if (reply->method != WALK_SEND) (void)snprintf(body, size, "{\"success\":true}");
    else if (reply->is_photo) (void)snprintf(body, size, "{\"id\":\"101\",\"post_id\":\"%s%u\"}", SERVICE_PREFIXES[service_place()], (unsigned)reply->number);
    else (void)snprintf(body, size, "{\"id\":\"%s%u\"}", SERVICE_PREFIXES[service_place()], (unsigned)reply->number);
}

uint16_t walk_service_body(char *body, size_t size, const walk_reply *reply) {
    if (walk_now()->channel == WALK_GOOGLE) service_google_body(body, size, reply);
    else service_facebook_body(body, size, reply);
    if (reply->is_gone && walk_now()->channel == WALK_GOOGLE) return 404;
    return reply->is_gone || reply->is_refused ? 400 : 200;
}

static void service_made(char *words, size_t size, int64_t made_utc) {
    const unsigned seconds = posting_kit_seconds(made_utc - SERVICE_MIDNIGHT_UTC);
    (void)snprintf(words, size, "2027-01-%02uT%02u:%02u:%02u", SERVICE_FIRST_DAY + seconds / SERVICE_DAY_S,
                   seconds % SERVICE_DAY_S / SERVICE_HOUR_S, seconds % SERVICE_HOUR_S / 60u, seconds % 60u);
}

static void service_row(char *row, size_t size, const walk_message *message) {
    char made[32];
    service_made(made, sizeof made, message->made_utc);
    if (walk_now()->channel == WALK_GOOGLE) {
        (void)snprintf(row, size, "{\"name\":\"accounts/100001/locations/200002/localPosts/live%u\",\"state\":\"LIVE\",\"createTime\":\"%sZ\",\"event\":%s}",
                       (unsigned)message->number, made, message->said[0] == '\0' ? "{}" : message->said);
    } else {
        (void)snprintf(row, size, "{\"id\":\"%s%u\",\"message\":\"%s\",\"created_time\":\"%s+0000\"}",
                       SERVICE_PREFIXES[service_place()], (unsigned)message->number, message->said, made);
    }
}

evstep_rc walk_answer_to(uint64_t go_seq, const e2e_answer_spec *spec) {
    static _Alignas(8) unsigned char room[sizeof(outcall_answered) + SERVICE_LIST];
    const size_t length = strlen(spec->body);
    const outcall_answered answer = {.go_seq = go_seq, .status = spec->status, .outcome = spec->outcome, .exchanged = spec->exchanged,
                                     .body_bytes = posting_kit_u32(length)};
    if (length > SERVICE_LIST) return EVSTEP_ARG;
    memcpy(room, &answer, sizeof answer);
    memcpy(room + sizeof answer, spec->body, length);
    return posting_bench_step(approval_kit_bench(), CHANNELS_OUTCALL_ANSWERED, room, posting_kit_u32(sizeof answer + length));
}

static const char *service_list(void) {
    static char list[SERVICE_LIST];
    static char row[SERVICE_ROW];
    size_t used = (size_t)snprintf(list, sizeof list, "%s", walk_now()->channel == WALK_GOOGLE ? "{\"localPosts\":[" : "{\"data\":[");
    const char *comma = "";
    for (uint32_t index = walk_now()->message_count; index > 0; index--) {
        const walk_message *message = &walk_now()->messages[index - 1u];
        if (message->is_online == 0) continue;
        service_row(row, sizeof row, message);
        used += (size_t)snprintf(list + used, sizeof list - used, "%s%s", comma, row);
        comma = ",";
    }
    (void)snprintf(list + used, sizeof list - used, "]}");
    return list;
}

static e2e_answer_spec service_one(void) {
    static char row[SERVICE_ROW];
    for (uint32_t index = 0; index < walk_now()->message_count; index++) {
        const walk_message *message = &walk_now()->messages[index];
        if (message->number != walk_now()->looked_at || message->is_online == 0) continue;
        service_row(row, sizeof row, message);
        return (e2e_answer_spec){.status = 200, .exchanged = 1, .body = row};
    }
    service_google_body(row, sizeof row, &(walk_reply){.is_gone = true});
    return (e2e_answer_spec){.status = 404, .exchanged = 1, .body = row};
}

static bool service_is_settled(void) {
    if (walk_open_loss(NULL) == NULL || !walk_post_tool(walk_now()->test, POSTING_TOOL_SHOW, "")) return false;
    return !approval_kit_says("state=unknown") && !approval_kit_says("state=waits_person");
}

bool walk_somebody_posts_the_same(ctest_t *test) {
    walk_world *world = walk_now();
    walk_message *message = &world->messages[world->message_count];
    (void)test;
    for (uint32_t index = 0; index < world->message_count; index++) {
        if (world->messages[index].is_foreign != 0) return false;
    }
    if (world->channel == WALK_TELEGRAM || world->message_count >= WALK_MESSAGES || world->call.said[0] == '\0') return false;
    *message = (walk_message){.number = WALK_FIRST_NUMBER + world->message_count, .is_online = 1, .is_foreign = 1, .made_utc = walk_clock()};
    memcpy(message->said, world->call.said, sizeof message->said);
    world->message_count += 1u;
    return true;
}

void walk_answer_look(void) {
    e2e_answer_spec spec = {.status = 200, .exchanged = 1};
    if (walk_now()->is_looking == 0) return;
    if (walk_now()->looked_at > 0) spec = service_one();
    else spec.body = service_list();
    walk_now()->is_looking = 0;
    rigor_require(walk_answer_to(walk_now()->look_seq, &spec) == EVSTEP_DONE);
    walk_read_log();
    e2e_drain_editorial(approval_kit_bench(), 3);
    walk_read_log();
    if (service_is_settled()) walk_simple_has_seen();
}
