#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/edge/access/tests/access_door_kit.h"

enum { HEAD_BYTES = 2, LOCAL_BIT = 1, OVER_BIT = 2, DONE_BIT = 4, UNSYNCED_BIT = 8, READING_BIT = 16, BODY_BIT = 32 };

typedef enum { START_NONE = 0, START_ANA, START_BORIS, START_ANA_TOKEN, START_ANA_LOCAL, START_TOKEN, STARTS } start_kind;

static char input[EDGEKIT_READ_BYTES];
static core_str_t sent;
static unsigned char shut_event[EDGEKIT_EVENT_BYTES];
static edgekit_outcome shut_outcome;
static edgekit_outcome outcome;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static start_kind start_of(const uint8_t *data) { return (start_kind)(data[1] % STARTS); }

static const char *token_of(start_kind start) {
    if (start == START_ANA_TOKEN || start == START_TOKEN) {
        return edgekit_token_ok;
    }
    return start == START_ANA_LOCAL ? access_door_local : NULL;
}

static const char *cookie_of(start_kind start) {
    if (start == START_NONE || start == START_TOKEN) {
        return NULL;
    }
    return start == START_BORIS ? access_door_cookie_boris : access_door_cookie_ana;
}

static void put_text(core_buf_t *out, const char *text) { core_buf_put_str(out, core_str_from_cstr(text)); }

static void put_field(core_buf_t *out, const char *name, const char *value) {
    if (value != NULL) {
        put_text(out, name);
        put_text(out, value);
        put_text(out, "\r\n");
    }
}

static void composed(const uint8_t *data, size_t size) {
    start_kind start = start_of(data);
    core_buf_t out;
    require(core_buf_init(&out, input, sizeof input));
    if (start != START_NONE) {
        put_text(&out, (data[0] & READING_BIT) != 0 ? "GET" : "POST");
        put_text(&out, " /mcp HTTP/1.1\r\nHost: h\r\n");
        put_field(&out, "Origin: ", edgekit_origin);
        put_field(&out, "Sec-Fetch-Site: ", "same-origin");
        put_field(&out, "Cf-Access-Jwt-Assertion: ", token_of(start));
        put_field(&out, "Cookie: ", cookie_of(start));
    }
    if (start != START_NONE && (data[0] & BODY_BIT) != 0) {
        put_text(&out, "Content-Length: ");
        core_buf_put_u64(&out, size - HEAD_BYTES);
        put_text(&out, "\r\n\r\n");
    }
    core_buf_put(&out, data + HEAD_BYTES, size - HEAD_BYTES);
    sent = core_buf_str(&out);
}

static void frame_filled(const uint8_t *data) {
    edge_frame *frame = edgekit_frame();
    memset(frame->bytes, 0, EDGEKIT_READ_BYTES);
    memcpy(frame->bytes, sent.ptr, sent.len);
    frame->len = 0;
    while (frame->len < sent.len) {
        frame->len++;
    }
    frame->peer_done = (data[0] & DONE_BIT) != 0;
}

static void run_with(const uint8_t *data, const access_door_world *world, bool shut, edgekit_outcome *result) {
    edgekit_variant variant = (data[0] & UNSYNCED_BIT) != 0 ? EDGEKIT_UNSYNCED : EDGEKIT_NORMAL;
    require(edgekit_setup(variant, EDGEKIT_MODE_ENFORCE));
    edgekit_rows()->endpoints[0].verbs = 7;
    edgekit_config()->door = shut ? NULL : &world->door;
    edgekit_config()->local = (data[0] & LOCAL_BIT) != 0 ? &world->table : NULL;
    frame_filled(data);
    (void)edgekit_run(result);
}

static bool input_has(const char *text) { return core_str_find(sent, core_str_from_cstr(text)) != CORE_NPOS; }

static bool event_has(const char *text) {
    return edgekit_contains(edgekit_event(), EDGEKIT_EVENT_BYTES, core_str_from_cstr(text));
}

static bool own_word(core_str_t kid) {
    return core_str_starts_with(kid, core_str_from_cstr("door:")) || access_door_is(kid, "local");
}

static bool same_as_shut(const uint8_t *data) {
    if ((data[0] & LOCAL_BIT) != 0 || input_has("__Host-door") || own_word(shut_outcome.kid)) {
        return true;
    }
    return outcome.returned == shut_outcome.returned && outcome.len == shut_outcome.len &&
           memcmp(edgekit_event(), shut_event, sizeof shut_event) == 0;
}

static bool person_named(const char *email) {
    if (outcome.check.verdict != 0 || outcome.check.identity != 1) {
        return false;
    }
    return outcome.returned != EDGE_RECEIVED || access_door_is(outcome.email, email);
}

static bool session_earned(const uint8_t *data) {
    if (!core_str_starts_with(outcome.kid, core_str_from_cstr("door:"))) {
        return true;
    }
    if (access_door_is(outcome.kid, "door:21")) {
        return (data[0] & OVER_BIT) == 0 && input_has(access_door_ana) && person_named(edgekit_email);
    }
    return access_door_is(outcome.kid, "door:22") && input_has(access_door_boris) && person_named("boris@example.test");
}

static bool local_earned(const uint8_t *data) {
    return !access_door_is(outcome.kid, "local") || ((data[0] & LOCAL_BIT) != 0 && input_has(access_door_local));
}

static bool cookie_kept_out(start_kind start) {
    const char *cookie = cookie_of(start);
    if (cookie == NULL) {
        return true;
    }
    return !event_has(start == START_BORIS ? access_door_boris : access_door_ana);
}

static void frame_checked(void) {
    const edge_frame *frame = edgekit_frame();
    if (outcome.returned == EDGE_NEED_MORE) {
        require(memcmp(frame->bytes, sent.ptr, sent.len) == 0);
    } else {
        require(edgekit_zero(frame->bytes, EDGEKIT_READ_BYTES));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    access_door_world *world = access_door_fresh();
    if (size < HEAD_BYTES || size > EDGEKIT_READ_BYTES / 2) {
        return 0;
    }
    if ((data[0] & OVER_BIT) != 0) {
        world->sessions.rows[0].until_us = access_door_now_us();
    }
    composed(data, size);
    run_with(data, world, true, &shut_outcome);
    memcpy(shut_event, edgekit_event(), sizeof shut_event);
    require(edgekit_read(shut_event, shut_outcome.len, shut_outcome.returned, &shut_outcome));
    run_with(data, world, false, &outcome);
    require(edgekit_valid(&outcome));
    require(edgekit_zero(edgekit_event() + outcome.len, EDGEKIT_EVENT_BYTES - outcome.len));
    require(same_as_shut(data));
    require(session_earned(data));
    require(local_earned(data));
    require(cookie_kept_out(start_of(data)));
    frame_checked();
    return 0;
}
