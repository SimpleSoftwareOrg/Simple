#include <string.h>

#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"

enum { OUTCOMES = 4 };

static const char *const RESOLVE_NAMES[] = {"pub_id", "outcome", "message", "url"};
static const char *const OUTCOME_NAMES[OUTCOMES] = {"", "online", "send_again", "not_online"};
static const posting_request_outcome OUTCOME_VALUES[OUTCOMES] = {POSTING_REQUEST_LOOK, POSTING_REQUEST_ONLINE,
                                                                 POSTING_REQUEST_SEND_AGAIN, POSTING_REQUEST_NOT_ONLINE};
static const char MESSAGE_SIGNS[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-:./";

static const args_keys RESOLVE_KEYS = {.names = RESOLVE_NAMES, .count = 4, .echo = ARGS_ECHO_NONE};
static const args_field PUB_ID_FIELD = {.name = "pub_id", .missing = "bad", .wrong = "bad"};
static const args_field OUTCOME_FIELD = {.name = "outcome", .missing = NULL, .wrong = "bad"};
static const args_field MESSAGE_FIELD = {.name = "message", .missing = NULL, .wrong = "bad"};
static const args_field URL_FIELD = {.name = "url", .missing = NULL, .wrong = "bad"};

static bool read_outcome(args_reader *reader, posting_request_resolve *resolve) {
    core_str_t name = {NULL, 0};
    args_rc given = args_string(reader, &OUTCOME_FIELD, &name);
    if (given != ARGS_GIVEN) return given == ARGS_ABSENT;
    for (uint32_t index = 1; index < OUTCOMES; index++) {
        if (!core_str_eq(name, core_str_from_cstr(OUTCOME_NAMES[index]))) continue;
        resolve->outcome = OUTCOME_VALUES[index];
        return true;
    }
    return false;
}

static bool message_is_plain(core_str_t message) {
    if (message.len == 0 || message.len > EDITORIAL_REMOTE_ID_MAX) return false;
    for (size_t index = 0; index < message.len; index++) {
        if (memchr(MESSAGE_SIGNS, message.ptr[index], sizeof MESSAGE_SIGNS - 1u) == NULL) return false;
    }
    return true;
}

static bool read_place(args_reader *reader, posting_request_resolve *resolve) {
    args_rc message = args_string(reader, &MESSAGE_FIELD, &resolve->message);
    args_rc url = args_string(reader, &URL_FIELD, &resolve->url);
    if (message == ARGS_FAILED || url == ARGS_FAILED) return false;
    if (message == ARGS_GIVEN && !message_is_plain(resolve->message)) return false;
    if (url == ARGS_GIVEN && (resolve->url.len == 0 || resolve->url.len > EDITORIAL_URL_MAX)) return false;
    return resolve->outcome == POSTING_REQUEST_ONLINE || (message == ARGS_ABSENT && url == ARGS_ABSENT);
}

bool posting_request_read_resolve(args_reader *reader, posting_request_resolve *resolve) {
    core_str_t pub_id = {NULL, 0};
    memset(resolve, 0, sizeof *resolve);
    args_known(reader, &RESOLVE_KEYS);
    if (args_string(reader, &PUB_ID_FIELD, &pub_id) != ARGS_GIVEN) return false;
    if (!posting_fields_parse_hex(pub_id, resolve->pub_id, EDITORIAL_ID_BYTES)) return false;
    return read_outcome(reader, resolve) && read_place(reader, resolve);
}
