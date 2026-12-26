#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/edge/access/src/access_internal.h"
#include "lib/view/caller/caller.h"

static const char door_mark[] = "door:";
static const char local_mark[] = "local";
static const char cookie_mark[] = "__Host-door=";
static const char pair_end[] = ";";
static const int64_t second_us = INT64_C(1000000);

_Static_assert(EDGE_SCRATCH_AT + SESSIONCHECK_TOKEN_SIGNS <= sizeof(httpsrv_req_t),
               "the held signs lie where the parsed request is wiped");

static core_str_t door_word(void) { return (core_str_t){door_mark, sizeof door_mark - 1u}; }

static core_str_t local_word(void) { return (core_str_t){local_mark, sizeof local_mark - 1u}; }

static core_str_t no_word(void) { return (core_str_t){local_mark, 0}; }

static bool door_whole(const edge_door *door) {
    if (door->sessions == NULL || door->members == NULL || door->address == NULL || door->used == NULL) {
        return false;
    }
    return door->origin.len > 0;
}

bool edge_access_ready(const edge_access_config *config) {
    if (config == NULL) {
        return false;
    }
    if (config->door == NULL) {
        return true;
    }
    if (config->mode == EDGE_MODE_LOG || !door_whole(config->door)) {
        return false;
    }
    return httproute_origin(config->origins, config->origin_count, config->door->origin);
}

static bool reading(uint8_t verb) { return verb == HTTPROUTE_GET || verb == HTTPROUTE_HEAD; }

static bool asked(const edge_job *job, sessioncheck_person *person) {
    const edge_door *door = job->config->door;
    const edge_request *request = &job->request;
    int64_t now_utc = job->frame->now_utc;
    sessioncheck_setup setup = {.sessions = door->sessions(door->context), .members = door->members(door->context),
                                .origin = door->origin, .used = door->used, .used_context = door->context};
    sessioncheck_request question = {.cookie = request->cookie, .origin = request->own_page,
                                     .fetch_site = request->fetch_site,
                                     .now_known = now_utc > 0 && now_utc <= INT64_MAX / second_us,
                                     .reading = reading(request->verb)};
    question.now_us = question.now_known ? now_utc * second_us : 0;
    return sessioncheck_run(&setup, &question, person);
}

static bool addressed(edge_job *job, const people_person *member) {
    const edge_door *door = job->config->door;
    size_t len;
    job->work.used = EDGE_WORK_BYTES;
    len = door->address(door->context, member, job->work.claim);
    if (len == 0 || len > EDGE_LOCAL_EMAIL_MAX) {
        return false;
    }
    job->session.address = (core_str_t){job->work.claim, len};
    return true;
}

static core_str_t signs_of(core_str_t line) {
    core_str_t mark = {cookie_mark, sizeof cookie_mark - 1u};
    core_str_t pair;
    core_str_t tail = line;
    bool more = true;
    while (more) {
        more = core_str_split_once(tail, (core_str_t){pair_end, sizeof pair_end - 1u}, &pair, &tail);
        pair = core_str_trim(pair);
        if (core_str_starts_with(pair, mark) && pair.len - mark.len >= SESSIONCHECK_TOKEN_SIGNS) {
            return (core_str_t){pair.ptr + mark.len, SESSIONCHECK_TOKEN_SIGNS};
        }
    }
    return (core_str_t){NULL, 0};
}

static void copies_wiped(edge_frame *frame, core_str_t signs) {
    size_t place = 0;
    size_t found = core_str_find((core_str_t){(const char *)frame->bytes, frame->len}, signs);
    while (found != CORE_NPOS) {
        place += found;
        memset(frame->bytes + place, 0, signs.len);
        found = core_str_find((core_str_t){(const char *)frame->bytes + place, frame->len - place}, signs);
    }
}

static void cookie_wiped(edge_job *job) {
    core_str_t signs = signs_of(job->request.cookie.value);
    core_str_t held = {(const char *)job->work.scratch, signs.len};
    if (signs.len > 0) {
        memcpy(job->work.scratch, signs.ptr, signs.len);
    }
    sessioncheck_wipe(job->frame->bytes, job->frame->len);
    if (held.len > 0) {
        copies_wiped(job->frame, held);
    }
}

void edge_door_ask(edge_job *job) {
    sessioncheck_person person;
    if (job->config->door == NULL) {
        return;
    }
    if (asked(job, &person)) {
        job->session.number = person.session;
        job->session.state = addressed(job, person.member) ? EDGE_SESSION_GOOD : EDGE_SESSION_NAMELESS;
    }
    cookie_wiped(job);
}

static bool own_word(core_str_t kid) { return core_str_starts_with(kid, door_word()) || core_str_eq(kid, local_word()); }

static void mark_local(edge_job *job) {
    const caller_check *check = &job->decision.check;
    if (job->config->local != NULL && check->verdict == EDGETOKEN_OK) {
        job->decision.kid = local_word();
    }
}

static bool goes_with_token(const edge_job *job) {
    if (job->session.state != EDGE_SESSION_GOOD) {
        return false;
    }
    if (job->decision.check.present == 0u) {
        return true;
    }
    return job->config->local == NULL && caller_email_equal(job->decision.email, job->session.address);
}

static void take_session(edge_job *job) {
    core_buf_t name;
    job->decision.check = (caller_check){.present = 1u, .checked = 1u, .verdict = EDGETOKEN_OK, .verdict_class = EDGETOKEN_PASS,
                                         .mode = EDGE_MODE_ENFORCE, .identity = EDGE_IDENTITY_EMAIL};
    job->decision.email = job->session.address;
    if (core_buf_init(&name, job->work.result->kid, sizeof job->work.result->kid)) {
        core_buf_put_str(&name, door_word());
        core_buf_put_u64(&name, job->session.number);
        job->decision.kid = core_buf_str(&name);
    }
}

bool edge_door_settle(edge_job *job) {
    if (job->config->door == NULL) {
        return true;
    }
    if (own_word(job->decision.kid)) {
        job->decision.kid = no_word();
    }
    if (job->session.state == EDGE_SESSION_NONE) {
        mark_local(job);
        return true;
    }
    if (!goes_with_token(job)) {
        return false;
    }
    take_session(job);
    return true;
}
