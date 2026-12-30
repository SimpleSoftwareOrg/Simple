#include <string.h>

#include "lib/edge/doorsign/doortalk.h"

enum { EVENT_STEP = 8 };

static const char nothing[] = "{}";

static const uint8_t reasons[] = {
    [PASSKEYCHECK_OK] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_ARG] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_CLIENT] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_TYPE] = PASSKEYS_BAD_TYPE,
    [PASSKEYCHECK_E_CHALLENGE] = PASSKEYS_BAD_CHALLENGE,
    [PASSKEYCHECK_E_ORIGIN] = PASSKEYS_BAD_ORIGIN,
    [PASSKEYCHECK_E_FRAME] = PASSKEYS_BAD_FRAME,
    [PASSKEYCHECK_E_DEVICE] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_KEY_FORM] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_ADDRESS] = PASSKEYS_BAD_ADDRESS,
    [PASSKEYCHECK_E_NOT_PRESENT] = PASSKEYS_NOT_PRESENT,
    [PASSKEYCHECK_E_NOT_VERIFIED] = PASSKEYS_NOT_VERIFIED,
    [PASSKEYCHECK_E_BACKUP] = PASSKEYS_BAD_BACKUP,
    [PASSKEYCHECK_E_BACKUP_CHANGED] = PASSKEYS_BAD_BACKUP,
    [PASSKEYCHECK_E_SIGNATURE] = PASSKEYS_BAD_SIGNATURE,
    [PASSKEYCHECK_E_COUNTER] = PASSKEYS_BAD_COUNTER,
    [PASSKEYCHECK_E_NO_KEY] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_ID] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_POINT] = PASSKEYS_BAD_DATA,
    [PASSKEYCHECK_E_INTERNAL] = PASSKEYS_BAD_DATA,
};

_Static_assert(sizeof reasons == PASSKEYCHECK_E_INTERNAL + 1, "each code of the check has a reason");

uint8_t doortalk_reason(passkeycheck_code code) { return reasons[code]; }

void doortalk_start(doortalk_result *result) {
    memset(result, 0, sizeof *result);
    doortalk_answer(result, DOORTALK_NOT_NOW);
}

void doortalk_answer(doortalk_result *result, uint16_t status) {
    memcpy(result->answer, nothing, sizeof nothing);
    result->answer_bytes = sizeof nothing - 1u;
    result->status = status;
}

bool doortalk_answer_open(doortalk_result *result, core_buf_t *out, json_writer_t *json) {
    if (!core_buf_init(out, result->answer, sizeof result->answer) || !json_w_init(json, out)) {
        return false;
    }
    json_w_begin_object(json);
    return true;
}

void doortalk_answer_close(doortalk_result *result, const json_writer_t *json, const core_buf_t *out) {
    if (!json_w_done(json)) {
        doortalk_answer(result, DOORTALK_NOT_NOW);
        return;
    }
    result->answer_bytes = core_buf_len(out);
    result->status = DOORTALK_GOOD;
}

void doortalk_put_key(json_writer_t *json, const char *name) { json_w_key(json, core_str_from_cstr(name)); }

void doortalk_put_bytes(json_writer_t *json, doortalk_work *work, core_str_t bytes) {
    const uint8_t *from = (const uint8_t *)bytes.ptr;
    json_w_string(json, (core_str_t){work->text, doortalk_text(from, bytes.len, work->text)});
}

void doortalk_put_question(json_writer_t *json, doortalk_work *work, const doortalk_open *row, core_str_t address) {
    doortalk_put_key(json, "challenge");
    doortalk_put_bytes(json, work, (core_str_t){(const char *)row->challenge, sizeof row->challenge});
    doortalk_put_key(json, "rpId");
    json_w_string(json, address);
}

void doortalk_answer_text(doortalk_result *result, uint16_t status, core_str_t text) {
    core_buf_t out;
    json_writer_t json;
    if (!doortalk_answer_open(result, &out, &json)) {
        doortalk_answer(result, status);
        return;
    }
    doortalk_put_key(&json, "text");
    json_w_string(&json, text);
    json_w_end_object(&json);
    doortalk_answer_close(result, &json, &out);
    if (result->status == DOORTALK_GOOD) {
        result->status = status;
    }
}

static void no_room(doortalk_result *result) {
    doortalk_start(result);
    result->payload_bytes = sizeof result->payload;
}

static void bytes_added(doortalk_result *result, const void *bytes, size_t size) {
    doortalk_event *event = &result->events[result->event_count - 1u];
    memcpy(result->payload + result->payload_bytes, bytes, size);
    result->payload_bytes += size;
    event->bytes += size;
}

void doortalk_say(doortalk_result *result, const ev_entry *entry, const void *fixed) {
    size_t start = (result->payload_bytes + EVENT_STEP - 1u) / EVENT_STEP * EVENT_STEP;
    if (result->event_count >= DOORTALK_EVENTS_MOST || start + entry->fixed_bytes > sizeof result->payload) {
        no_room(result);
        return;
    }
    result->payload_bytes = start;
    result->events[result->event_count] = (doortalk_event){.entry = entry, .payload = result->payload + start};
    result->event_count++;
    bytes_added(result, fixed, entry->fixed_bytes);
}

void doortalk_say_more(doortalk_result *result, core_str_t bytes) {
    if (result->event_count == 0 || bytes.len > sizeof result->payload - result->payload_bytes) {
        no_room(result);
    } else if (bytes.len > 0) {
        bytes_added(result, bytes.ptr, bytes.len);
    }
}

void doortalk_refused(doortalk_result *result, const passkeys_refused *refused) {
    result->event_count = 0;
    result->payload_bytes = 0;
    doortalk_say(result, &passkeys_refused_entry, refused);
    doortalk_answer(result, DOORTALK_NOT_ACCEPTED);
}
