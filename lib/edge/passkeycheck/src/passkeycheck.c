#include "lib/edge/passkeycheck/passkeycheck.h"

#include <stdbool.h>
#include <string.h>

#include "lib/edge/passkeycheck/src/passkeycheck_steps.h"
#include "lib/fmt/sha256/sha256.h"

static bool arguments_ok(const passkeycheck_question *question, const passkeycheck_answer *answer,
                         const passkeycheck_work *work) {
    return question != NULL && answer != NULL && work != NULL && question->challenge != NULL &&
           question->address.len > 0 && question->origin.len > 0 && answer->client.ptr != NULL &&
           answer->device.bytes != NULL;
}

static passkeycheck_code signature_step(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                        passkeycheck_work *work) {
    es256_work_t room = {work->verify, sizeof work->verify, 0};
    es256_bytes_t message = {work->message, answer->device.size + PASSKEYCHECK_HASH_BYTES};
    memcpy(work->message, answer->device.bytes, answer->device.size);
    if (!sha256_of(answer->client.ptr, answer->client.len, work->message + answer->device.size)) {
        return PASSKEYCHECK_E_INTERNAL;
    }
    switch (es256_verify(&question->stored->key, message, answer->signature, &room)) {
    case ES256_OK:
        return PASSKEYCHECK_OK;
    case ES256_E_FORM:
    case ES256_E_BAD:
        return PASSKEYCHECK_E_SIGNATURE;
    case ES256_E_KEY:
        return PASSKEYCHECK_E_POINT;
    default:
        return PASSKEYCHECK_E_INTERNAL;
    }
}

static bool counter_ok(uint32_t stored, uint32_t sent) {
    return sent > stored || (sent == 0 && stored == 0);
}

static passkeycheck_code touch_device_step(const passkeycheck_question *question, es256_bytes_t bytes,
                                           passkeydata_device *device) {
    passkeycheck_code code;
    if (bytes.size > PASSKEYCHECK_TOUCH_DEVICE_MOST) {
        return PASSKEYCHECK_E_DEVICE;
    }
    code = passkeycheck_device_step(question, bytes, device);
    if (code != PASSKEYCHECK_OK) {
        return code;
    }
    return ((device->flags ^ question->stored->flags) & PASSKEYDATA_MAY_BACK_UP) != 0 ? PASSKEYCHECK_E_BACKUP_CHANGED
                                                                                      : PASSKEYCHECK_OK;
}

static passkeycheck_code touch_steps(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                     passkeycheck_work *work, passkeydata_device *device) {
    passkeycheck_code code = passkeycheck_client_step(question, answer->client, "webauthn.get", work);
    if (code != PASSKEYCHECK_OK) {
        return code;
    }
    code = touch_device_step(question, answer->device, device);
    if (code != PASSKEYCHECK_OK) {
        return code;
    }
    code = signature_step(question, answer, work);
    if (code != PASSKEYCHECK_OK) {
        return code;
    }
    return counter_ok(question->stored->counter, device->counter) ? PASSKEYCHECK_OK : PASSKEYCHECK_E_COUNTER;
}

passkeycheck_code passkeycheck_touch(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                     passkeycheck_work *work, passkeycheck_used *used) {
    passkeydata_device device;
    passkeycheck_code code;
    if (used == NULL) {
        return PASSKEYCHECK_E_ARG;
    }
    *used = (passkeycheck_used){0};
    if (!arguments_ok(question, answer, work) || question->stored == NULL || answer->signature.bytes == NULL) {
        return PASSKEYCHECK_E_ARG;
    }
    code = touch_steps(question, answer, work, &device);
    if (code == PASSKEYCHECK_OK) {
        *used = (passkeycheck_used){device.counter, device.flags};
    }
    return code;
}

static passkeycheck_code key_step(const passkeydata_device *device, es256_key_t *key) {
    if ((device->flags & PASSKEYDATA_NEW_KEY) == 0) {
        return PASSKEYCHECK_E_NO_KEY;
    }
    if (device->id_size < PASSKEYCHECK_ID_LEAST) {
        return PASSKEYCHECK_E_ID;
    }
    switch (es256_key_set(key, device->x, device->y)) {
    case ES256_OK:
        return PASSKEYCHECK_OK;
    case ES256_E_KEY:
        return PASSKEYCHECK_E_POINT;
    default:
        return PASSKEYCHECK_E_INTERNAL;
    }
}

static passkeycheck_code new_steps(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                   passkeycheck_work *work, passkeycheck_passkey *made) {
    passkeydata_device device;
    passkeycheck_code code = passkeycheck_client_step(question, answer->client, "webauthn.create", work);
    if (code != PASSKEYCHECK_OK) {
        return code;
    }
    code = passkeycheck_device_step(question, answer->device, &device);
    if (code != PASSKEYCHECK_OK) {
        return code;
    }
    code = key_step(&device, &made->key);
    if (code == PASSKEYCHECK_OK) {
        made->key_id = device.id;
        made->id_size = device.id_size;
        made->counter = device.counter;
        made->flags = device.flags;
    }
    return code;
}

passkeycheck_code passkeycheck_new(const passkeycheck_question *question, const passkeycheck_answer *answer,
                                   passkeycheck_work *work, passkeycheck_passkey *made) {
    if (made == NULL) {
        return PASSKEYCHECK_E_ARG;
    }
    *made = (passkeycheck_passkey){0};
    return arguments_ok(question, answer, work) ? new_steps(question, answer, work, made) : PASSKEYCHECK_E_ARG;
}
