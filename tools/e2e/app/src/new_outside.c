#include <string.h>

#include "tools/e2e/app/src/new_internal.h"

enum { NEW_SERVED_STATUS = 200 };

static const char no_body[] = "-";
static const char keys_service[] = "signin";

bool e2e_outside(e2e_runner *runner, const e2e_outside_setup *setup, core_buf_t *exchanges) {
    if (runner == NULL || setup == NULL || setup->services > E2E_OUTSIDE_ALL) return false;
    runner->outside = *setup;
    runner->exchanges = exchanges;
    return true;
}

void new_outside_clear(e2e_runner *runner) {
    memset(&runner->outside, 0, sizeof runner->outside);
    e2e_outside_queue_clear(&runner->outside_queue);
    runner->exchanges = NULL;
    runner->serve = NULL;
    runner->given_credentials = (core_str_t){NULL, 0};
    runner->step_number = 0;
    runner->failure = E2E_OK;
    runner->blobs = (hostsim_place){NULL, 0, 0};
}

bool e2e_outside_blobs(e2e_runner *runner, void *storage, size_t storage_bytes) {
    if (runner == NULL || storage == NULL || storage_bytes == 0) return false;
    runner->blobs = (hostsim_place){storage, storage_bytes, 0};
    return true;
}

static bool mark_fits(uint64_t mark) {
    return mark != 0 && mark <= E2E_BLOB_STORE_BYTES - E2E_FILE_ROOM;
}

bool new_outside_blobs_fit(const e2e_runner *runner, const root_config *root) {
    return runner->blobs.storage == NULL || mark_fits(hostsim_push_mark(root));
}

hostsim_place new_outside_blobs(const e2e_runner *runner, const root_config *root) {
    hostsim_place place = runner->blobs;
    uint64_t mark = hostsim_push_mark(root);
    if (place.storage == NULL || !mark_fits(mark)) {
        return (hostsim_place){NULL, 0, 0};
    }
    place.data_bytes = (size_t)mark + E2E_FILE_ROOM;
    return place;
}

static void put_access(core_buf_t *text, const char *key, const char *setting) {
    core_buf_put_str(text, core_str_from_cstr(key));
    core_buf_put_char(text, '=');
    core_buf_put_str(text, hostsim_setting(setting));
    core_buf_put_char(text, '\n');
}

static bool access_line(core_str_t line) {
    return core_str_starts_with(line, core_str_from_cstr("ACCESS_"));
}

static void put_given(core_buf_t *text, core_str_t given) {
    size_t start = 0;
    for (size_t index = 0; index <= given.len; index++) {
        core_str_t line = {given.ptr + start, index - start};
        if (index < given.len && given.ptr[index] != '\n') continue;
        if (line.len > 0 && line.ptr[0] != '#' && !access_line(line)) {
            core_buf_put_str(text, line);
            core_buf_put_char(text, '\n');
        }
        start = index + 1u;
    }
}

const char *new_outside_credentials(e2e_runner *runner) {
    core_buf_t text;
    if (runner->outside.services == 0 && runner->outside.venue_length == 0) return NULL;
    if (!core_buf_init(&text, runner->credentials, sizeof runner->credentials)) return NULL;
    put_access(&text, "ACCESS_ISSUER", "issuer");
    put_access(&text, "ACCESS_AUDIENCE", "audience");
    put_access(&text, "ACCESS_READER_CLIENT_ID", "reader_client_id");
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_MODE=enforce\n"));
    if (runner->given_credentials.len > 0) {
        put_given(&text, runner->given_credentials);
        return core_buf_overflow(&text) ? NULL : core_buf_cstr(&text);
    }
    if (!e2e_outside_credentials(&text, &runner->outside)) return NULL;
    return core_buf_cstr(&text);
}

bool new_outside_answer(e2e_runner *runner, const case_step *step, uint32_t step_index) {
    if (runner->outside.services == 0) return false;
    if (core_str_eq(case_text(runner->file, step->answer.service), core_str_from_cstr(keys_service))) return false;
    if (!e2e_outside_queue_add(&runner->outside_queue, step_index)) runner->failure = E2E_E_FULL;
    return true;
}

static uint16_t status_of(uint32_t status) {
    uint16_t narrow = 0;
    while (narrow < status && narrow < UINT16_MAX) narrow++;
    return narrow;
}

static https_outcome scripted(e2e_runner *runner, uint32_t step_index, const https_exchange *call,
                              https_reply *reply) {
    const case_answer *answer = &runner->file->step[step_index].answer;
    core_str_t path = case_text(runner->file, answer->body);
    core_buf_t into;
    runner->counts.scripted++;
    if (!core_buf_init(&into, (char *)call->answer, call->capacity)) return HTTPS_BAD_ANSWER;
    if (!core_str_eq(path, core_str_from_cstr(no_body)) &&
        (runner->bodies.read == NULL || !runner->bodies.read(runner->bodies.context, path, &into))) {
        runner->failure = E2E_E_BODY;
        return HTTPS_UNREACHABLE;
    }
    reply->exchanged = 1;
    if (core_buf_overflow(&into)) return HTTPS_TOO_LARGE;
    reply->status = status_of(answer->status);
    reply->body_len = core_buf_len(&into);
    return HTTPS_ANSWERED;
}

static https_outcome served(e2e_runner *runner, const e2e_outside_call *asked, const https_exchange *call,
                            https_reply *reply) {
    e2e_asked request = {core_str_from_cstr(asked->route.service), e2e_outside_operation(&asked->route),
                                asked->request.body};
    core_buf_t into;
    if (!core_buf_init(&into, (char *)call->answer, call->capacity)) return HTTPS_BAD_ANSWER;
    if (!runner->serve(&request, &into)) return HTTPS_UNREACHABLE;
    reply->exchanged = 1;
    if (core_buf_overflow(&into)) return HTTPS_TOO_LARGE;
    reply->status = NEW_SERVED_STATUS;
    reply->body_len = core_buf_len(&into);
    return HTTPS_ANSWERED;
}

static https_outcome answered(e2e_runner *runner, const e2e_outside_call *asked, const https_exchange *call,
                              https_reply *reply) {
    uint32_t step_index = 0;
    if (e2e_outside_queue_take(&runner->outside_queue, runner->file, &asked->route, &step_index)) {
        return scripted(runner, step_index, call, reply);
    }
    if (runner->serve != NULL) return served(runner, asked, call, reply);
    runner->counts.unanswered++;
    return HTTPS_UNREACHABLE;
}

static https_outcome serve(void *context, const https_exchange *call, https_reply *reply) {
    e2e_runner *runner = context;
    const https_wire *wire = call->wire;
    e2e_outside_call asked = {{wire->method, wire->host, wire->path, wire->body}, {NULL, 0, {0}}};
    https_outcome outcome;
    uint32_t status;
    if (!e2e_outside_route_of(&asked.request, runner->outside.services, &asked.route)) return HTTPS_UNREACHABLE;
    runner->counts.outside++;
    new_crash_served(runner, &asked);
    outcome = answered(runner, &asked, call, reply);
    status = outcome == HTTPS_ANSWERED ? reply->status : E2E_OUTSIDE_UNANSWERED;
    e2e_outside_log(runner->exchanges, runner->step_number, &asked, status);
    return outcome;
}

static const hostsim_serve_ops new_outside_serve_ops = {.serve = serve};

const hostsim_serve_ops *new_outside_server(void) { return &new_outside_serve_ops; }
